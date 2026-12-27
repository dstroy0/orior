// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// cargo_scan.c: a file of Rust read as the search for tests reads it, off the leaves that its grammar plugin's walk
// saves. Its tokens are the attributes that mark a test, and the names that declare functions and modules. Also the
// braces of regions and the ends of statements. Last, the tests and the modules that it contains
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/base/sort/sort.h"
#include "../../../../includes/text/json_tree/json_tree.h"
#include "../../../../includes/text/text.h"
#include "../code/symbols_internal.h"
#include "../editor/files.h"
#include "cargo_tests.h"

#include "embed_dispatch_layout.h"

typedef struct CliCargoTestsACtx CliCargoTestsACtx;
typedef struct CliCargoTestsTextCtx CliCargoTestsTextCtx;
typedef struct CliCargoTestsTextSizeCtx CliCargoTestsTextSizeCtx;
typedef struct CliCargoTestsCtx CliCargoTestsCtx;

// what a token of Rust's text is to the search, by its leaf's roles. That is an attribute that marks a test, and the
// name that declares a function or a module. Also the brace that opens or closes a region, and the end of a statement
#define CLI_RUST_TEST 0u
#define CLI_RUST_FUNCTION 1u
#define CLI_RUST_MODULE 2u
#define CLI_RUST_OPEN 3u
#define CLI_RUST_CLOSE 4u
#define CLI_RUST_END 5u

// A token: its type, where its text starts in the file and its bytes, and the line it is on, counted from 0
typedef struct
{
    unsigned int type;
    unsigned long long start;
    unsigned int size;
    unsigned int line;
} CliRustToken;

// What one file contains for the search: a test, or a module that the file names with `mod name;`. That is where the
// modules written in the file that it is in start in the capacity's names, joined by `::`, and its name. Also the line
// that a test's name is on
typedef struct
{
    int test;
    unsigned long long inline_names;
    unsigned long long name;
    unsigned int line;
} CliRustItem;

// What the search reads into: one file's tokens, in a cell of their count. Also what the followed files contain, stored
// in turn as the search follows each file. The call lets it go once the search finishes it and the files that it names.
// Last, the bytes that their names take, each in a cell at their max
typedef struct
{
    CliRustToken *tokens;
    unsigned int token_count;
    unsigned long long token_capacity;
    CliRustItem *items;
    unsigned int item_count;
    unsigned long long item_capacity;
    char *names;
    unsigned long long name_used;
    unsigned long long name_capacity;
} CliCargoScan;

// A target and its first file, as a path from the package's folder
typedef struct
{
    unsigned int type;
    char name[NAME_MAX_LEN];
    char path[PATH_MAX_LEN];
} CliCargoFirst;

// the next line of `size` bytes from `at`, trimmed, as its start and length. 1, or 0 where none remains
// (cargo_scan.c)
static int cli_cargo_line(const CliCargoTestsTextCtx *args);
// the name of the package that a Cargo.toml describes, into `name`, sized for NAME_MAX_LEN. 1, or 0 where it
// describes none
static int cli_cargo_package_name(const CliCargoTestsCtx *args);
// `a` and `b` joined by `between`, into `out`, sized for `capacity`, with either left out where it is empty
static void cli_cargo_join(const CliCargoTestsACtx *args);
// the targets of the package that a Cargo.toml in `folder` describes, `package` its name, each with its first file.
// That is the library, the binaries and the tests, as Cargo finds them. Their count into `count`
static const CliCargoFirst *cli_cargo_targets(const CliCargoTestsTextSizeCtx *args);
// the targets cli_cargo_targets found given back, which their next finding does as well (cargo_scan.c)
static void cli_cargo_firsts_free(void);

// the tokens of `size` bytes of Rust, read off the leaves that its grammar's walk saves, each with the line that it is
// on. The call counts them, then puts them into a cell of their count, and gives the cell of the file before back
// (cargo_scan.c)
static void cli_cargo_tokens(const CliCargoTestsCtx *args);
// what the tokens contain, put after what the search contains. The count put
static unsigned int cli_cargo_scan(const CliCargoTestsCtx *args);

struct CliCargoTestsACtx
{
    const char *a;
    const char *b;
    const char *between;
    char *out;
    unsigned long long capacity;
};

struct CliCargoTestsTextCtx
{
    const char *text;
    unsigned long long size;
    unsigned long long *at;
    const char **line;
    unsigned long long *length;
};

struct CliCargoTestsTextSizeCtx
{
    const char *text;
    unsigned long long size;
    const char *folder;
    const char *package;
    unsigned int *count;
};

struct CliCargoTestsCtx
{
    const char *text;
    unsigned long long size;
    char *name;
};

typedef struct
{
    int (*cargo_line)(const CliCargoTestsTextCtx *args);
} CliCargoTestsTextNs;
EMBED_TABLE_LAYOUT(CliCargoTestsTextNs, cargo_line);
EMBED_TABLE_STORAGE CliCargoTestsTextNs cli_cargo_tests_text_internal EMBED_UNUSED = {
    .cargo_line = cli_cargo_line,
};

typedef struct
{
    int (*cargo_package_name)(const CliCargoTestsCtx *args);
    void (*cargo_tokens)(const CliCargoTestsCtx *args);
    unsigned int (*cargo_scan)(const CliCargoTestsCtx *args);
} CliCargoTestsNsTable;
EMBED_TABLE_LAYOUT(CliCargoTestsNsTable, cargo_package_name, cargo_tokens, cargo_scan);
EMBED_TABLE_STORAGE CliCargoTestsNsTable cli_cargo_tests_internal EMBED_UNUSED = {
    .cargo_package_name = cli_cargo_package_name,
    .cargo_tokens = cli_cargo_tokens,
    .cargo_scan = cli_cargo_scan,
};

typedef struct
{
    void (*cargo_join)(const CliCargoTestsACtx *args);
} CliCargoTestsANs;
EMBED_TABLE_LAYOUT(CliCargoTestsANs, cargo_join);
EMBED_TABLE_STORAGE CliCargoTestsANs cli_cargo_tests_a_internal EMBED_UNUSED = {
    .cargo_join = cli_cargo_join,
};

typedef struct
{
    const CliCargoFirst *(*cargo_targets)(const CliCargoTestsTextSizeCtx *args);
} CliCargoTestsTextSizeNs;
EMBED_TABLE_LAYOUT(CliCargoTestsTextSizeNs, cargo_targets);
EMBED_TABLE_STORAGE CliCargoTestsTextSizeNs cli_cargo_tests_text_size_internal EMBED_UNUSED = {
    .cargo_targets = cli_cargo_targets,
};

static CliCargoScan s_cli_cargo_scan;

// the max modules written in one another at once
#define CLI_CARGO_INLINE 256u

// no token
#define CLI_RUST_NONE 0xffffffffu

typedef struct
{
    const char *text;
    const CliLeafRead *read;
    const CliLeaf *leaf;
    unsigned int at;
    const unsigned int *inline_names;
    unsigned int count;
    unsigned int name;
    int test;
    unsigned long long length;
    unsigned int *opened_names;
    unsigned long long *opened_depths;
    unsigned int *open_pointer;
    unsigned long long *depth_pointer;
} CargoScanCtx;
// what a leaf is to the search by its bits, CLI_RUST_NONE where it is no token. That is a mark of no bytes, a string, a
// comment, and every other leaf that the search does not read
EMBED_INLINE unsigned int scan_type(const CargoScanCtx *args)
{
    const unsigned long long is = args->leaf->is;
    if ((args->leaf->to == args->leaf->from) || ((is & (CLI_LEAF_STRING | CLI_LEAF_COMMENT)) != 0u))
    {
        return CLI_RUST_NONE;
    }
    if ((is & CLI_LEAF_TEST) != 0u)
    {
        return CLI_RUST_TEST;
    }
    if (((is & CLI_LEAF_DECLARES) != 0u) && ((is & CLI_LEAF_FUNCTION) != 0u))
    {
        return CLI_RUST_FUNCTION;
    }
    if (((is & CLI_LEAF_DECLARES) != 0u) && ((is & CLI_LEAF_MODULE) != 0u))
    {
        return CLI_RUST_MODULE;
    }
    if (((is & CLI_LEAF_REGION) != 0u) && ((is & CLI_LEAF_OPEN) != 0u))
    {
        return CLI_RUST_OPEN;
    }
    if (((is & CLI_LEAF_REGION) != 0u) && ((is & CLI_LEAF_CLOSE) != 0u))
    {
        return CLI_RUST_CLOSE;
    }
    return ((is & CLI_LEAF_STATEMENT) != 0u) ? CLI_RUST_END : CLI_RUST_NONE;
}

// the tokens among the leaves counted, each put where the tokens' cell fits one more
EMBED_INLINE void scan_tokens_append(const CargoScanCtx *args)
{
    const CliLeafRead *const read = args->read;
    s_cli_cargo_scan.token_count = 0u;
    for (unsigned int at = 0u; at < read->count; at += 1u)
    {
        const CliLeaf *const leaf = &read->leaf[at];
        const unsigned int type = EMBED_CALL(scan_type, CargoScanCtx, .leaf = leaf);
        if (type == CLI_RUST_NONE)
        {
            continue;
        }
        if (s_cli_cargo_scan.token_count < s_cli_cargo_scan.token_capacity)
        {
            // a leaf's bytes fit an unsigned int, as the call reads a file's tokens whole
            s_cli_cargo_scan.tokens[s_cli_cargo_scan.token_count] =
                (CliRustToken){type, leaf->from, (unsigned int)(leaf->to - leaf->from), leaf->line};
        }
        s_cli_cargo_scan.token_count += 1u;
    }
}

static void cli_cargo_tokens(const CliCargoTestsCtx *args)
{
    g_platform_guard->buf_release(s_cli_cargo_scan.tokens, g_cargo_owner);
    s_cli_cargo_scan.tokens = EMBED_NULL;
    s_cli_cargo_scan.token_capacity = 0ULL;
    s_cli_cargo_scan.token_count = 0u;
    CliLeafRead read;
    const int leaved = EMBED_CALL(cli_symbols_text_internal.language_leaves_save, CliSymbolsTextCtx, .id = "rust",
                                  .text = args->text, .size = args->size, .read = &read);
    if (leaved)
    {
        EMBED_CALL(scan_tokens_append, CargoScanCtx, .read = &read);
        const unsigned long long counted = s_cli_cargo_scan.token_count;
        s_cli_cargo_scan.tokens =
            (counted != 0ULL)
                ? g_platform_guard->temporary_buf_alloc(counted * EMBED_SIZEOF(CliRustToken), g_cargo_owner)
                : EMBED_NULL;
        s_cli_cargo_scan.token_capacity = (s_cli_cargo_scan.tokens != EMBED_NULL) ? counted : 0ULL;
        EMBED_CALL(scan_tokens_append, CargoScanCtx, .read = &read);
        s_cli_cargo_scan.token_count = (unsigned int)s_cli_cargo_scan.token_capacity;
    }
    g_platform_guard->buf_release(read.leaf, g_leaves_owner);
}

// the type of the token at `at`, CLI_RUST_NONE past the tokens
EMBED_INLINE unsigned int scan_type_at(const CargoScanCtx *args)
{
    return (args->at < s_cli_cargo_scan.token_count) ? s_cli_cargo_scan.tokens[args->at].type : CLI_RUST_NONE;
}

// `length` bytes put in the names, ended by a 0, in the names' cell. Where they start
EMBED_INLINE unsigned long long scan_name_append(const CargoScanCtx *args)
{
    const unsigned long long at = s_cli_cargo_scan.name_used;
    memor.cpy(&(MemoriaCfg){.dst = s_cli_cargo_scan.names + at, .src = args->text, .bytes = args->length});
    s_cli_cargo_scan.names[at + args->length] = '\0';
    s_cli_cargo_scan.name_used += args->length + 1ULL;
    return at;
}

// a test or a module stored, with the modules written in the file it is in, `count` of them by their tokens
EMBED_INLINE void scan_item_append(const CargoScanCtx *args)
{
    char joined[4096];
    VerbaLinea line = {joined, EMBED_SIZEOF(joined), 0ULL};
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        const CliRustToken *const token = &s_cli_cargo_scan.tokens[args->inline_names[at]];
        mmgr_line_put(&line, (at > 0u) ? "::" : "");
        mmgr_line_put_n(&line, args->text + token->start, token->size);
    }
    const CliRustToken *const named = &s_cli_cargo_scan.tokens[args->name];
    const unsigned long long names_max = s_cli_cargo_scan.name_used + line.at + 1ULL + named->size + 1ULL;
    if ((s_cli_cargo_scan.item_count >= s_cli_cargo_scan.item_capacity) || (names_max > s_cli_cargo_scan.name_capacity))
    {
        return;
    }
    const unsigned long long inline_at = EMBED_CALL(scan_name_append, CargoScanCtx, .text = joined, .length = line.at);
    const unsigned long long name_at =
        EMBED_CALL(scan_name_append, CargoScanCtx, .text = args->text + named->start, .length = named->size);
    s_cli_cargo_scan.items[s_cli_cargo_scan.item_count] = (CliRustItem){args->test, inline_at, name_at, named->line};
    s_cli_cargo_scan.item_count += 1u;
}

// the module that the name at `at` declares. The call stores one in a file of its own, ended by its statement's end. It
// opens one written here, opened by its brace, and puts its name among the open ones with the depth that it opens at.
// Where the tokens go on
EMBED_INLINE unsigned int scan_module(const CargoScanCtx *args)
{
    const unsigned int at = args->at;
    unsigned int *const open = args->open_pointer;
    const unsigned int next = EMBED_CALL(scan_type_at, CargoScanCtx, .at = at + 1u);
    if (next == CLI_RUST_END)
    {
        EMBED_CALL(scan_item_append, CargoScanCtx, .text = args->text, .inline_names = args->opened_names,
                   .count = *open, .name = at, .test = 0);
        return at + 2u;
    }
    if ((next == CLI_RUST_OPEN) && (*open < CLI_CARGO_INLINE))
    {
        args->opened_names[*open] = at;
        args->opened_depths[*open] = *args->depth_pointer;
        *open += 1u;
        *args->depth_pointer += 1ULL;
        return at + 2u;
    }
    return at + 1u;
}

static unsigned int cli_cargo_scan(const CliCargoTestsCtx *args)
{
    if (s_cli_cargo_scan.items == EMBED_NULL)
    {
        const unsigned long long item_bytes = (unsigned long long)CLI_CARGO_FOUND * EMBED_SIZEOF(CliRustItem);
        char *const cell = g_platform_guard->temporary_buf_alloc(item_bytes + CLI_CARGO_TEXT, g_cargo_owner);
        if (cell != EMBED_NULL)
        {
            s_cli_cargo_scan.items = (CliRustItem *)(void *)cell;
            s_cli_cargo_scan.item_capacity = CLI_CARGO_FOUND;
            s_cli_cargo_scan.names = cell + item_bytes;
            s_cli_cargo_scan.name_capacity = CLI_CARGO_TEXT;
        }
    }
    const unsigned int first = s_cli_cargo_scan.item_count;
    unsigned int inline_names[CLI_CARGO_INLINE];
    unsigned long long inline_depths[CLI_CARGO_INLINE];
    unsigned int open = 0u;
    unsigned long long depth = 0ULL;
    int marked = 0;
    unsigned int at = 0u;
    while (at < s_cli_cargo_scan.token_count)
    {
        const unsigned int type = s_cli_cargo_scan.tokens[at].type;
        if (type == CLI_RUST_TEST)
        {
            marked = 1;
        }
        else if (type == CLI_RUST_MODULE)
        {
            at = EMBED_CALL(scan_module, CargoScanCtx, .text = args->text, .at = at, .opened_names = inline_names,
                            .opened_depths = inline_depths, .open_pointer = &open, .depth_pointer = &depth);
            marked = 0;
            continue;
        }
        else if (type == CLI_RUST_FUNCTION)
        {
            if (marked)
            {
                EMBED_CALL(scan_item_append, CargoScanCtx, .text = args->text, .inline_names = inline_names,
                           .count = open, .name = at, .test = 1);
            }
            marked = 0;
        }
        else if (type == CLI_RUST_OPEN)
        {
            depth += 1ULL;
            marked = 0;
        }
        else if (type == CLI_RUST_CLOSE)
        {
            depth -= (depth > 0ULL) ? 1ULL : 0ULL;
            open -= ((open > 0u) && (inline_depths[open - 1u] == depth)) ? 1u : 0u;
        }
        else
        {
            marked = 0;
        }
        at += 1u;
    }
    return s_cli_cargo_scan.item_count - first;
}

// A Cargo.toml read as the search for tests reads it. That is its lines and values, its package's
// name, and its package's targets, each with its first file, as Cargo finds them

// the max targets of a package and entries of a folder that Cargo finds targets in, and those that the call takes each
// list with
#define CLI_CARGO_TARGETS 1024u
#define CLI_CARGO_ENTRIES 1024u

// The tables of a manifest that list a binary or a test, as the call reads them
typedef struct
{
    int bin;
    char name[NAME_MAX_LEN];
    char path[PATH_MAX_LEN];
    int named;
    int pathed;
} CliCargoListing;

typedef struct
{
    const char *value;
    unsigned long long length;
    char *out;
    unsigned long long capacity;
    const char *text;
    unsigned int type;
    const char *name;
    const char *path;
    unsigned int from;
    unsigned int to;
    const char *dir;
    char *path_out;
    CliCargoListing *tables;
    unsigned int count;
    int *autobins_out;
    int *autotests_out;
    const char *table;
    const char *key;
    const CliCargoListing *listing;
    const char *package;
} CargoTargetsCtx;
// a TOML value as text: a string's contents in either quotes, or the bare word before a comment, into `out`, which
// sized for `capacity`
EMBED_INLINE void found_toml_value(const CargoTargetsCtx *args)
{
    const char *value = args->value;
    unsigned long long length = args->length;
    while ((length > 0ULL) &&
           (cellul.chr(&(CatenaFinitaCfg){.src = " \t\r", .cap = POOL_BYTES, .byte = value[0]}) != EMBED_NULL))
    {
        value += 1;
        length -= 1ULL;
    }
    while ((length > 0ULL) && (cellul.chr(&(CatenaFinitaCfg){
                                   .src = " \t\r", .cap = POOL_BYTES, .byte = value[length - 1ULL]}) != EMBED_NULL))
    {
        length -= 1ULL;
    }
    VerbaLinea line = {args->out, args->capacity, 0ULL};
    if ((length > 0ULL) && ((value[0] == '"') || (value[0] == '\'')))
    {
        const char *const closed = memor.chr(&(MemoriaCfg){.src = value + 1, .val = value[0], .bytes = length - 1ULL});
        mmgr_line_put_n(&line, value + 1,
                        (closed != EMBED_NULL) ? (unsigned long long)(closed - value) - 1ULL : length - 1ULL);
        mmgr_line_finish(&line);
        return;
    }
    const char *const comment = memor.chr(&(MemoriaCfg){.src = value, .val = '#', .bytes = length});
    unsigned long long size = (comment != EMBED_NULL) ? (unsigned long long)(comment - value) : length;
    while ((size > 0ULL) && (cellul.chr(&(CatenaFinitaCfg){
                                 .src = " \t\r", .cap = POOL_BYTES, .byte = value[size - 1ULL]}) != EMBED_NULL))
    {
        size -= 1ULL;
    }
    mmgr_line_put_n(&line, value, size);
    mmgr_line_finish(&line);
}

// `length` bytes trimmed of ASCII whitespace into `out`, sized for `capacity`
EMBED_INLINE void found_trim(const CargoTargetsCtx *args)
{
    const char *text = args->text;
    unsigned long long length = args->length;
    while ((length > 0ULL) &&
           (cellul.chr(&(CatenaFinitaCfg){.src = " \t\r", .cap = POOL_BYTES, .byte = text[0]}) != EMBED_NULL))
    {
        text += 1;
        length -= 1ULL;
    }
    while ((length > 0ULL) && (cellul.chr(&(CatenaFinitaCfg){
                                   .src = " \t\r", .cap = POOL_BYTES, .byte = text[length - 1ULL]}) != EMBED_NULL))
    {
        length -= 1ULL;
    }
    VerbaLinea line = {args->out, args->capacity, 0ULL};
    mmgr_line_put_n(&line, text, length);
    mmgr_line_finish(&line);
}

static int cli_cargo_line(const CliCargoTestsTextCtx *args)
{
    unsigned long long *at = args->at;
    const char **line = args->line;
    unsigned long long *length = args->length;
    if (*at >= args->size)
    {
        return 0;
    }
    const TextLine bounds =
        EMBED_CALL(platform_text_at.line_at, TextAtCfg, .text = args->text, .at = *at, .size = args->size);
    unsigned long long start = *at;
    unsigned long long end = bounds.stop;
    *at = bounds.next;
    while ((start < end) && (cellul.chr(&(CatenaFinitaCfg){
                                 .src = " \t\r\f\v", .cap = POOL_BYTES, .byte = args->text[start]}) != EMBED_NULL))
    {
        start += 1ULL;
    }
    while ((end > start) && (cellul.chr(&(CatenaFinitaCfg){
                                 .src = " \t\r\f\v", .cap = POOL_BYTES, .byte = args->text[end - 1ULL]}) != EMBED_NULL))
    {
        end -= 1ULL;
    }
    *line = args->text + start;
    *length = end - start;
    return 1;
}

static int cli_cargo_package_name(const CliCargoTestsCtx *args)
{
    int in_package = 0;
    unsigned long long at = 0ULL;
    const char *line = EMBED_NULL;
    unsigned long long length = 0ULL;
    while (EMBED_CALL(cli_cargo_tests_text_internal.cargo_line, CliCargoTestsTextCtx, .text = args->text,
                      .size = args->size, .at = &at, .line = &line, .length = &length))
    {
        if ((length > 0ULL) && (line[0] == '['))
        {
            in_package =
                (length == 9ULL) && (memor.cmp(&(MemoriaCfg){.src = line, .other = "[package]", .bytes = 9u}) == 0);
            continue;
        }
        const char *const equal =
            in_package ? memor.chr(&(MemoriaCfg){.src = line, .val = '=', .bytes = length}) : EMBED_NULL;
        if (equal == EMBED_NULL)
        {
            continue;
        }
        unsigned long long key = (unsigned long long)(equal - line);
        while ((key > 0ULL) && (cellul.chr(&(CatenaFinitaCfg){
                                    .src = " \t", .cap = POOL_BYTES, .byte = line[key - 1ULL]}) != EMBED_NULL))
        {
            key -= 1ULL;
        }
        if ((key == 4ULL) && (memor.cmp(&(MemoriaCfg){.src = line, .other = "name", .bytes = 4u}) == 0))
        {
            EMBED_CALL(found_toml_value, CargoTargetsCtx, .value = equal + 1,
                       .length = length - (unsigned long long)(equal - line) - 1ULL, .out = args->name,
                       .capacity = NAME_MAX_LEN);
            return 1;
        }
    }
    return 0;
}

static void cli_cargo_join(const CliCargoTestsACtx *args)
{
    VerbaLinea line = {args->out, args->capacity, 0ULL};
    mmgr_line_put(&line, args->a);
    mmgr_line_put(&line, ((args->a[0] != '\0') && (args->b[0] != '\0')) ? args->between : "");
    mmgr_line_put(&line, args->b);
    mmgr_line_finish(&line);
}

// The targets of one package, and what Cargo finds on its own in a folder of it. Each list is a cell of its capacity at
// their max
typedef struct
{
    CliCargoFirst *firsts;
    unsigned int count;
    unsigned int capacity;
    CliCargoFirst *entries;
    unsigned int entry_count;
    unsigned int entry_capacity;
    const char *folder;
    const char *dir;
} CliCargoTargets;

static CliCargoTargets s_targets;

static void cli_cargo_firsts_free(void)
{
    g_platform_guard->buf_release(s_targets.firsts, g_cargo_owner);
    s_targets.firsts = EMBED_NULL;
    s_targets.count = 0u;
    s_targets.capacity = 0u;
}

// a target put with its first file
EMBED_INLINE void found_first(const CargoTargetsCtx *args)
{
    unsigned int type = args->type;
    if (s_targets.count < s_targets.capacity)
    {
        CliCargoFirst *const first = &s_targets.firsts[s_targets.count];
        first->type = type;
        memor.cpy(&(MemoriaCfg){.dst = first->name,
                                .src = args->name,
                                .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = POOL_BYTES}) + 1u});
        memor.cpy(&(MemoriaCfg){.dst = first->path,
                                .src = args->path,
                                .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = POOL_BYTES}) + 1u});
        s_targets.count += 1u;
    }
}

// whether one that the manifest lists, from `from` to `to`, already takes a target's first file
EMBED_INLINE int found_alloc(const CargoTargetsCtx *args)
{
    for (unsigned int at = args->from; at < args->to; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = s_targets.firsts[at].path, .other = args->path, .cap = POOL_BYTES}))
        {
            return 1;
        }
    }
    return 0;
}

// an entry of a folder Cargo finds targets in: a file by its stem, or a folder of its own with a main.rs
static void found_entry(const EachNameIsFolderCfg *args)
{
    if (s_targets.entry_count == s_targets.entry_capacity)
    {
        return;
    }
    CliCargoFirst *const entry = &s_targets.entries[s_targets.entry_count];
    const embed_word length = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = POOL_BYTES});
    char path[PATH_MAX_LEN];
    if (!args->is_folder && (length >= 3u) &&
        (memor.cmp(&(MemoriaCfg){.src = args->name + length - 3u, .other = ".rs", .bytes = 3u}) == 0))
    {
        VerbaLinea line = {entry->name, EMBED_SIZEOF(entry->name), 0ULL};
        mmgr_line_put_n(&line, args->name, length - 3u);
        mmgr_line_finish(&line);
        EMBED_CALL(cli_cargo_tests_a_internal.cargo_join, CliCargoTestsACtx, .a = s_targets.dir, .b = args->name,
                   .between = "/", .out = entry->path, .capacity = EMBED_SIZEOF(entry->path));
        s_targets.entry_count += 1u;
        return;
    }
    char main_file[PATH_MAX_LEN];
    char inside[PATH_MAX_LEN];
    EMBED_CALL(cli_cargo_tests_a_internal.cargo_join, CliCargoTestsACtx, .a = s_targets.dir, .b = args->name,
               .between = "/", .out = path, .capacity = EMBED_SIZEOF(path));
    EMBED_CALL(cli_cargo_tests_a_internal.cargo_join, CliCargoTestsACtx, .a = path, .b = "main.rs", .between = "/",
               .out = inside, .capacity = EMBED_SIZEOF(inside));
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_targets.folder, .relative = inside, .joined = main_file);
    if (args->is_folder && EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = main_file))
    {
        memor.cpy(&(MemoriaCfg){.dst = entry->name,
                                .src = args->name,
                                .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = POOL_BYTES}) + 1u});
        memor.cpy(&(MemoriaCfg){.dst = entry->path,
                                .src = inside,
                                .bytes = cellul.len(&(CatenaFinitaCfg){.src = inside, .cap = POOL_BYTES}) + 1u});
        s_targets.entry_count += 1u;
    }
}

static int found_entry_order(const void *left, const void *right)
{
    const CliCargoFirst *const one = (const CliCargoFirst *)left;
    const CliCargoFirst *const other = (const CliCargoFirst *)right;
    const int named = EMBED_CALL(text_size_one.order, TextSizeOneCfg, .one = one->name, .other_pointer = other->name);
    return (named != 0)
               ? named
               : EMBED_CALL(text_size_one.order, TextSizeOneCfg, .one = one->path, .other_pointer = other->path);
}

// the files that Cargo finds on its own in `dir` of the package's folder, by their names. The call puts each as a
// target of `type`, where the manifest lists none with that first file
EMBED_INLINE void found_auto(const CargoTargetsCtx *args)
{
    const char *dir = args->dir;
    char folder[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_targets.folder, .relative = dir, .joined = folder);
    s_targets.dir = dir;
    s_targets.entry_count = 0u;
    (void)EMBED_CALL(query_folder_each_internal.folder_each, QueryFolderEachCtx, .folder = folder, .each = found_entry,
                     .context_bytess = EMBED_NULL);
    EMBED_CALL(sort_records, SortRecordsCfg, .base = s_targets.entries, .count = s_targets.entry_count,
               .size = EMBED_SIZEOF(s_targets.entries[0]), .order = found_entry_order);
    for (unsigned int at = 0u; at < s_targets.entry_count; at += 1u)
    {
        if (!EMBED_CALL(found_alloc, CargoTargetsCtx, .from = args->from, .to = args->to,
                        .path = s_targets.entries[at].path))
        {
            EMBED_CALL(found_first, CargoTargetsCtx, .type = args->type, .name = s_targets.entries[at].name,
                       .path = s_targets.entries[at].path);
        }
    }
}

// a path as Cargo reads one: forward slashes, with no `./` before it
EMBED_INLINE void found_clean(const CargoTargetsCtx *args)
{
    EMBED_CALL(text_size_from.swap, TextSizeFromCfg, .text_out = args->path_out,
               .size = cellul.len(&(CatenaFinitaCfg){.src = args->path_out, .cap = POOL_BYTES}), .from = '\\',
               .to = '/');
    embed_word start = 0u;
    while ((args->path_out[start] == '.') && (args->path_out[start + 1u] == '/'))
    {
        start += 2u;
    }
    memor.move_down(
        &(MemoriaCfg){.dst = args->path_out,
                      .src = args->path_out + start,
                      .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->path_out + start, .cap = POOL_BYTES}) + 1u});
}

// a table's header line, the `length` bytes at `text`: its name trimmed into `out`, sized for `capacity`; whether it
// lists a target, an array table [[bin]] or [[test]]
EMBED_INLINE int found_header(const CargoTargetsCtx *args)
{
    const char *const line = args->text;
    const unsigned long long length = args->length;
    const int doubled = (length >= 2ULL) && (line[0] == '[') && (line[1] == '[');
    const unsigned long long open = doubled ? 2ULL : 1ULL;
    const char *const closed =
        doubled ? cellul.find(
                      &(CatenaFinitaCfg){.src = line + open, .cap = POOL_BYTES, .other = "]]", .other_cap = POOL_BYTES})
                : memor.chr(&(MemoriaCfg){.src = line + open, .val = ']', .bytes = length - open});
    const unsigned long long end =
        ((closed != EMBED_NULL) && (closed < line + length)) ? (unsigned long long)(closed - line) : length;
    EMBED_CALL(found_trim, CargoTargetsCtx, .text = line + open, .length = end - open, .out = args->out,
               .capacity = args->capacity);
    return doubled && ((cellul.eq(&(CatenaFinitaCfg){.src = args->out, .other = "bin", .cap = POOL_BYTES})) ||
                       (cellul.eq(&(CatenaFinitaCfg){.src = args->out, .other = "test", .cap = POOL_BYTES})));
}

// a `key = value` line read under the table `table`. The package's autobins and autotests go into `autobins_out` and
// `autotests_out`, and the lib's path into `path_out`. A listed target's name and path go into the last of the `count`
// tables listed in `tables`
EMBED_INLINE void found_setting_put(const CargoTargetsCtx *args)
{
    const char *const table = args->table;
    const char *const key = args->key;
    const char *const value = args->value;
    const int package = cellul.eq(&(CatenaFinitaCfg){.src = table, .other = "package", .cap = POOL_BYTES});
    const int listing = (cellul.eq(&(CatenaFinitaCfg){.src = table, .other = "bin", .cap = POOL_BYTES})) ||
                        (cellul.eq(&(CatenaFinitaCfg){.src = table, .other = "test", .cap = POOL_BYTES}));
    CliCargoListing *const last = (listing && (args->count > 0u)) ? &args->tables[args->count - 1u] : EMBED_NULL;
    const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = value, .cap = POOL_BYTES}) + 1u;
    if (package && (cellul.eq(&(CatenaFinitaCfg){.src = key, .other = "autobins", .cap = POOL_BYTES})))
    {
        *args->autobins_out = (!cellul.eq(&(CatenaFinitaCfg){.src = value, .other = "false", .cap = POOL_BYTES}));
    }
    else if (package && (cellul.eq(&(CatenaFinitaCfg){.src = key, .other = "autotests", .cap = POOL_BYTES})))
    {
        *args->autotests_out = (!cellul.eq(&(CatenaFinitaCfg){.src = value, .other = "false", .cap = POOL_BYTES}));
    }
    else if ((cellul.eq(&(CatenaFinitaCfg){.src = table, .other = "lib", .cap = POOL_BYTES})) &&
             (cellul.eq(&(CatenaFinitaCfg){.src = key, .other = "path", .cap = POOL_BYTES})))
    {
        memor.cpy(&(MemoriaCfg){.dst = args->path_out, .src = value, .bytes = size});
        EMBED_CALL(found_clean, CargoTargetsCtx, .path_out = args->path_out);
    }
    else if ((last != EMBED_NULL) && (cellul.eq(&(CatenaFinitaCfg){.src = key, .other = "name", .cap = POOL_BYTES})))
    {
        // a value holds a path's room, a name holds less, and a name cut short would name another target. A listing
        // whose name passes its room stays unnamed, and the read lists no target of it
        if (size <= EMBED_SIZEOF(last->name))
        {
            memor.cpy(&(MemoriaCfg){.dst = last->name, .src = value, .bytes = size});
            last->named = 1;
        }
    }
    else if ((last != EMBED_NULL) && (cellul.eq(&(CatenaFinitaCfg){.src = key, .other = "path", .cap = POOL_BYTES})))
    {
        memor.cpy(&(MemoriaCfg){.dst = last->path, .src = value, .bytes = size});
        last->pathed = 1;
    }
}

// the manifest, the `length` bytes at `text`, read. The [[bin]] and [[test]] tables that it lists go into `tables`, at
// max `capacity` of them. The package's autobins and autotests go into `autobins_out` and `autotests_out`, and the
// lib's path into `path_out`. The count of tables listed
EMBED_INLINE unsigned int found_manifest_read(const CargoTargetsCtx *args)
{
    char table[NAME_MAX_LEN] = "";
    unsigned int list_entries = 0u;
    unsigned long long at = 0ULL;
    const char *line = EMBED_NULL;
    unsigned long long length = 0ULL;
    while (EMBED_CALL(cli_cargo_tests_text_internal.cargo_line, CliCargoTestsTextCtx, .text = args->text,
                      .size = args->length, .at = &at, .line = &line, .length = &length))
    {
        const char *const equal = memor.chr(&(MemoriaCfg){.src = line, .val = '=', .bytes = length});
        if ((length >= 1ULL) && (line[0] == '['))
        {
            const int lists = EMBED_CALL(found_header, CargoTargetsCtx, .text = line, .length = length, .out = table,
                                         .capacity = EMBED_SIZEOF(table));
            if (lists && (list_entries < args->capacity))
            {
                args->tables[list_entries] = (CliCargoListing){
                    cellul.eq(&(CatenaFinitaCfg){.src = table, .other = "bin", .cap = POOL_BYTES}), "", "", 0, 0};
                list_entries += 1u;
            }
        }
        else if (equal != EMBED_NULL)
        {
            char key[64];
            char value[PATH_MAX_LEN];
            EMBED_CALL(found_trim, CargoTargetsCtx, .text = line, .length = (unsigned long long)(equal - line),
                       .out = key, .capacity = EMBED_SIZEOF(key));
            EMBED_CALL(found_toml_value, CargoTargetsCtx, .value = equal + 1,
                       .length = length - (unsigned long long)(equal - line) - 1ULL, .out = value,
                       .capacity = EMBED_SIZEOF(value));
            EMBED_CALL(found_setting_put, CargoTargetsCtx, .table = table, .key = key, .value = value,
                       .tables = args->tables, .count = list_entries, .autobins_out = args->autobins_out,
                       .autotests_out = args->autotests_out, .path_out = args->path_out);
        }
    }
    return list_entries;
}

// the target that `listing` lists, put among the targets with its first file. That is the path that it gives, or
// src/main.rs for a binary with the name of the `package`. Else it is its name under src/bin or tests
EMBED_INLINE void found_listed(const CargoTargetsCtx *args)
{
    const CliCargoListing *const entry = args->listing;
    char path[PATH_MAX_LEN];
    VerbaLinea path_line = {path, EMBED_SIZEOF(path), 0ULL};
    if (entry->pathed)
    {
        mmgr_line_put(&path_line, entry->path);
    }
    else if (entry->bin &&
             (cellul.eq(&(CatenaFinitaCfg){.src = entry->name, .other = args->package, .cap = POOL_BYTES})))
    {
        mmgr_line_put(&path_line, "src/main.rs");
    }
    else
    {
        mmgr_line_put(&path_line, entry->bin ? "src/bin/" : "tests/");
        mmgr_line_put(&path_line, entry->name);
        mmgr_line_put(&path_line, ".rs");
    }
    mmgr_line_finish(&path_line);
    EMBED_CALL(found_clean, CargoTargetsCtx, .path_out = path);
    EMBED_CALL(found_first, CargoTargetsCtx, .type = entry->bin ? CLI_CARGO_BIN : CLI_CARGO_TEST, .name = entry->name,
               .path = path);
}

static const CliCargoFirst *cli_cargo_targets(const CliCargoTestsTextSizeCtx *args)
{
    const char *folder = args->folder;
    unsigned int *count = args->count;
    cli_cargo_firsts_free();
    s_targets.folder = folder;
    s_targets.firsts = g_platform_guard->temporary_buf_alloc(
        (unsigned long long)CLI_CARGO_TARGETS * EMBED_SIZEOF(CliCargoFirst), g_cargo_owner);
    s_targets.capacity = (s_targets.firsts != EMBED_NULL) ? CLI_CARGO_TARGETS : 0u;
    // the folder's entries and the tables that the manifest lists, given back as the call finds the targets
    const unsigned long long entry_bytes = (unsigned long long)CLI_CARGO_ENTRIES * EMBED_SIZEOF(CliCargoFirst);
    char *const work = g_platform_guard->temporary_buf_alloc(
        entry_bytes + ((unsigned long long)CLI_CARGO_TARGETS * EMBED_SIZEOF(CliCargoListing)), g_cargo_owner);
    s_targets.entries = EMBED_NULL;
    s_targets.entry_capacity = 0u;
    CliCargoListing *tables = EMBED_NULL;
    unsigned int listing_capacity = 0u;
    if (work != EMBED_NULL)
    {
        s_targets.entries = (CliCargoFirst *)(void *)work;
        s_targets.entry_capacity = CLI_CARGO_ENTRIES;
        tables = (CliCargoListing *)(void *)(work + entry_bytes);
        listing_capacity = CLI_CARGO_TARGETS;
    }
    int autobins = 1;
    int autotests = 1;
    char lib[PATH_MAX_LEN] = "src/lib.rs";
    const unsigned int list_entries = EMBED_CALL(
        found_manifest_read, CargoTargetsCtx, .text = args->text, .length = args->size, .tables = tables,
        .capacity = listing_capacity, .autobins_out = &autobins, .autotests_out = &autotests, .path_out = lib);
    char lib_full[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = folder, .relative = lib, .joined = lib_full);
    if (EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = lib_full))
    {
        EMBED_CALL(found_first, CargoTargetsCtx, .type = CLI_CARGO_LIB, .name = "", .path = lib);
    }
    const unsigned int listing_first = s_targets.count;
    for (unsigned int one = 0u; one < list_entries; one += 1u)
    {
        if (tables[one].named)
        {
            EMBED_CALL(found_listed, CargoTargetsCtx, .listing = &tables[one], .package = args->package);
        }
    }
    const unsigned int reserved = s_targets.count;
    char main_file[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = folder, .relative = "src/main.rs", .joined = main_file);
    if (autobins && EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = main_file) &&
        !EMBED_CALL(found_alloc, CargoTargetsCtx, .from = listing_first, .to = reserved, .path = "src/main.rs"))
    {
        EMBED_CALL(found_first, CargoTargetsCtx, .type = CLI_CARGO_BIN, .name = args->package, .path = "src/main.rs");
    }
    if (autobins)
    {
        EMBED_CALL(found_auto, CargoTargetsCtx, .dir = "src/bin", .type = CLI_CARGO_BIN, .from = listing_first,
                   .to = reserved);
    }
    if (autotests)
    {
        EMBED_CALL(found_auto, CargoTargetsCtx, .dir = "tests", .type = CLI_CARGO_TEST, .from = listing_first,
                   .to = reserved);
    }
    g_platform_guard->buf_release(work, g_cargo_owner);
    s_targets.entries = EMBED_NULL;
    s_targets.entry_count = 0u;
    s_targets.entry_capacity = 0u;
    *count = s_targets.count;
    return s_targets.firsts;
}

// The Rust tests of a tree. That is each package's targets as Cargo finds them, and each target's
// modules followed from its first file, `mod name;` by `mod name;`, for the functions marked as tests

// What the search of one package records. It holds the tree, where the tests go, the manifest, package and target,
// and the files the search follows. It holds where each starts in their texts, both in cells at their max
typedef struct
{
    const char *root;
    CliCargoTests *tests;
    const char *manifest;
    const char *package;
    CliCargoTarget target;
    unsigned long long *seen;
    unsigned long long seen_count;
    unsigned long long seen_capacity;
    char *seen_text;
    unsigned long long seen_used;
    unsigned long long seen_text_capacity;
} CliCargoWalk;

int cli_cargo_is_rust(const CliCargoTestsIdCfg *args)
{
    const char *const path =
        cellul.find(&(CatenaFinitaCfg){.src = args->id, .cap = POOL_BYTES, .other = "::", .other_cap = POOL_BYTES});
    const embed_word length = (path != EMBED_NULL) ? (embed_word)(path - args->id)
                                                   : cellul.len(&(CatenaFinitaCfg){.src = args->id, .cap = POOL_BYTES});
    return (length >= 3u) &&
           (memor.cmp(&(MemoriaCfg){.src = args->id + length - 3u, .other = ".rs", .bytes = 3u}) == 0);
}

typedef struct
{
    CliCargoTests *tests;
    const char *text;
    unsigned long long length;
    CliCargoWalk *walk;
    const char *file;
    const char *path;
    const CliRustItem *item;
    int owner_folder;
} CargoFoundCtx;
// A text put in the tests' texts, in the newest piece where it has capacity, else in a new piece put before it. A
// text put stays where it is. Returns where it is, "" where it does not fit or the pool has no piece for it
EMBED_INLINE const char *found_append(const CargoFoundCtx *args)
{
    if (args->tests->used + args->length + 1ULL > CLI_CARGO_TEXT)
    {
        args->tests->full = 1;
        return "";
    }
    CliCargoPiece *piece = args->tests->pieces;
    if ((piece == EMBED_NULL) || ((piece->used + args->length + 1ULL) > piece->capacity))
    {
        const unsigned long long capacity =
            ((args->length + 1ULL) > CLI_CARGO_PIECE) ? (args->length + 1ULL) : CLI_CARGO_PIECE;
        // the piece is the find's own, given back as the call that found the tests ends
        piece = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*piece) + capacity, g_cargo_owner);
        if (piece == EMBED_NULL)
        {
            args->tests->full = 1;
            return "";
        }
        *piece = (CliCargoPiece){args->tests->pieces, 0ULL, capacity};
        args->tests->pieces = piece;
    }
    char *const at = piece->text + piece->used;
    memor.cpy(&(MemoriaCfg){.dst = at, .src = args->text, .bytes = args->length});
    at[args->length] = '\0';
    piece->used += args->length + 1ULL;
    args->tests->used += args->length + 1ULL;
    return at;
}

// whether the search followed a file of the package already: 1, else it records the file as followed and returns 0
EMBED_INLINE int found_visit(const CargoFoundCtx *args)
{
    for (unsigned long long at = 0ULL; at < args->walk->seen_count; at += 1ULL)
    {
        if (cellul.eq(&(CatenaFinitaCfg){
                .src = args->walk->seen_text + args->walk->seen[at], .other = args->file, .cap = POOL_BYTES}))
        {
            return 1;
        }
    }
    const embed_word length = cellul.len(&(CatenaFinitaCfg){.src = args->file, .cap = POOL_BYTES}) + 1u;
    if ((args->walk->seen_count < args->walk->seen_capacity) &&
        (args->walk->seen_used + length <= args->walk->seen_text_capacity))
    {
        memor.cpy(
            &(MemoriaCfg){.dst = args->walk->seen_text + args->walk->seen_used, .src = args->file, .bytes = length});
        args->walk->seen[args->walk->seen_count] = args->walk->seen_used;
        args->walk->seen_count += 1ULL;
        args->walk->seen_used += length;
    }
    return 0;
}

// a test the search found put with its names
EMBED_INLINE void found_test(const CargoFoundCtx *args)
{
    const char *file = args->file;
    const char *const inline_names = s_cli_cargo_scan.names + args->item->inline_names;
    const char *const name = s_cli_cargo_scan.names + args->item->name;
    CliCargoTests *const tests = args->walk->tests;
    if (tests->count >= tests->capacity)
    {
        tests->full = 1;
        return;
    }
    char inside[4096];
    char full[4096];
    char id[PATH_MAX_LEN + 4096u];
    EMBED_CALL(cli_cargo_tests_a_internal.cargo_join, CliCargoTestsACtx, .a = inline_names, .b = name,
               .between = "::", .out = inside, .capacity = EMBED_SIZEOF(inside));
    EMBED_CALL(cli_cargo_tests_a_internal.cargo_join, CliCargoTestsACtx, .a = args->path, .b = inside,
               .between = "::", .out = full, .capacity = EMBED_SIZEOF(full));
    EMBED_CALL(cli_cargo_tests_a_internal.cargo_join, CliCargoTestsACtx, .a = file, .b = inside,
               .between = "::", .out = id, .capacity = EMBED_SIZEOF(id));
    CliCargoFound *const found = &tests->found[tests->count];
    found->test.id = EMBED_CALL(found_append, CargoFoundCtx, .tests = tests, .text = id,
                                .length = cellul.len(&(CatenaFinitaCfg){.src = id, .cap = POOL_BYTES}));
    found->test.file = EMBED_CALL(found_append, CargoFoundCtx, .tests = tests, .text = file,
                                  .length = cellul.len(&(CatenaFinitaCfg){.src = file, .cap = POOL_BYTES}));
    found->test.class_name =
        (inline_names[0] != '\0')
            ? EMBED_CALL(found_append, CargoFoundCtx, .tests = tests, .text = inline_names,
                         .length = cellul.len(&(CatenaFinitaCfg){.src = inline_names, .cap = POOL_BYTES}))
            : EMBED_NULL;
    found->test.name = EMBED_CALL(found_append, CargoFoundCtx, .tests = tests, .text = name,
                                  .length = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = POOL_BYTES}));
    found->test.line = args->item->line;
    found->manifest = args->walk->manifest;
    found->package = args->walk->package;
    found->target = args->walk->target;
    found->full = EMBED_CALL(found_append, CargoFoundCtx, .tests = tests, .text = full,
                             .length = cellul.len(&(CatenaFinitaCfg){.src = full, .cap = POOL_BYTES}));
    tests->count += 1u;
}

// The modules of `file`, a path in the tree whose own module path is `path`, followed. The walk finds each test it
// contains, and follows each module it names with `mod name;` in turn. A target's first file, or a mod.rs, has its
// modules' files beside it. Any other file keeps them in the folder of its own name
static void found_walk(const CargoFoundCtx *args)
{
    const char *path = args->path;
    if (found_visit(args))
    {
        return;
    }
    char full[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = args->walk->root, .relative = args->file, .joined = full);
    unsigned long long size = 0ULL;
    const unsigned char *const bytes = EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = full,
                                                  .size_pointer = &size, .owner = g_cargo_owner);
    if (bytes == EMBED_NULL)
    {
        return;
    }
    const unsigned int first = s_cli_cargo_scan.item_count;
    const unsigned long long names = s_cli_cargo_scan.name_used;
    unsigned int count = 0u;
    if (EMBED_CALL(json_tree_size.utf8_valid, JsonTreeSizeCfg, .bytes = (const char *)bytes, .size = size))
    {
        EMBED_CALL(cli_cargo_tests_internal.cargo_tokens, CliCargoTestsCtx, .text = (const char *)bytes, .size = size);
        count = EMBED_CALL(cli_cargo_tests_internal.cargo_scan, CliCargoTestsCtx, .text = (const char *)bytes);
    }
    g_platform_guard->buf_release((void *)(embed_word)bytes, g_cargo_owner);
    for (unsigned int at = first; at < first + count; at += 1u)
    {
        if (s_cli_cargo_scan.items[at].test)
        {
            EMBED_CALL(found_test, CargoFoundCtx, .walk = args->walk, .file = args->file, .path = path,
                       .item = &s_cli_cargo_scan.items[at]);
        }
    }
    char base[PATH_MAX_LEN];
    const char *const slash =
        EMBED_CALL(text_byte.last, TextByteCfg, .text = args->file,
                   .length_value = cellul.len(&(CatenaFinitaCfg){.src = args->file, .cap = POOL_BYTES}), .byte = '/');
    const embed_word folder_size = (slash != EMBED_NULL) ? (embed_word)(slash - args->file) : 0u;
    embed_word stem_size = cellul.len(&(CatenaFinitaCfg){.src = args->file, .cap = POOL_BYTES}) -
                           ((slash != EMBED_NULL) ? folder_size + 1u : 0u);
    const char *const stem = (slash != EMBED_NULL) ? slash + 1 : args->file;
    while ((stem_size >= 3u) &&
           (memor.cmp(&(MemoriaCfg){.src = stem + stem_size - 3u, .other = ".rs", .bytes = 3u}) == 0))
    {
        stem_size -= 3u;
    }
    VerbaLinea base_line = {base, EMBED_SIZEOF(base), 0ULL};
    mmgr_line_put_n(&base_line, args->file, folder_size);
    if (!args->owner_folder)
    {
        mmgr_line_put(&base_line, (folder_size > 0u) ? "/" : "");
        mmgr_line_put_n(&base_line, stem, stem_size);
    }
    mmgr_line_finish(&base_line);
    for (unsigned int at = first; at < first + count; at += 1u)
    {
        const CliRustItem item = s_cli_cargo_scan.items[at];
        if (item.test)
        {
            continue;
        }
        const char *const inline_names = s_cli_cargo_scan.names + item.inline_names;
        const char *const name = s_cli_cargo_scan.names + item.name;
        char dir[PATH_MAX_LEN];
        char tail[PATH_MAX_LEN];
        char whole[4096];
        char inner[4096];
        VerbaLinea dir_line = {dir, EMBED_SIZEOF(dir), 0ULL};
        mmgr_line_put(&dir_line, base);
        for (const char *one = inline_names; *one != '\0';)
        {
            const char *const next =
                cellul.find(&(CatenaFinitaCfg){.src = one, .cap = POOL_BYTES, .other = "::", .other_cap = POOL_BYTES});
            const embed_word length = (next != EMBED_NULL)
                                          ? (embed_word)(next - one)
                                          : cellul.len(&(CatenaFinitaCfg){.src = one, .cap = POOL_BYTES});
            mmgr_line_put(&dir_line, (dir_line.at > 0ULL) ? "/" : "");
            mmgr_line_put_n(&dir_line, one, length);
            one += length + ((next != EMBED_NULL) ? 2u : 0u);
        }
        mmgr_line_finish(&dir_line);
        EMBED_CALL(cli_cargo_tests_a_internal.cargo_join, CliCargoTestsACtx, .a = inline_names, .b = name,
                   .between = "::", .out = inner, .capacity = EMBED_SIZEOF(inner));
        EMBED_CALL(cli_cargo_tests_a_internal.cargo_join, CliCargoTestsACtx, .a = path, .b = inner,
                   .between = "::", .out = whole, .capacity = EMBED_SIZEOF(whole));
        char flat[PATH_MAX_LEN];
        char nested[PATH_MAX_LEN];
        VerbaLinea tail_line = {tail, EMBED_SIZEOF(tail), 0ULL};
        mmgr_line_put(&tail_line, name);
        mmgr_line_put(&tail_line, ".rs");
        mmgr_line_finish(&tail_line);
        EMBED_CALL(cli_cargo_tests_a_internal.cargo_join, CliCargoTestsACtx, .a = dir, .b = tail, .between = "/",
                   .out = flat, .capacity = EMBED_SIZEOF(flat));
        tail_line.at = 0ULL;
        mmgr_line_put(&tail_line, name);
        mmgr_line_put(&tail_line, "/mod.rs");
        mmgr_line_finish(&tail_line);
        EMBED_CALL(cli_cargo_tests_a_internal.cargo_join, CliCargoTestsACtx, .a = dir, .b = tail, .between = "/",
                   .out = nested, .capacity = EMBED_SIZEOF(nested));
        char flat_full[PATH_MAX_LEN];
        char nested_full[PATH_MAX_LEN];
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = args->walk->root, .relative = flat, .joined = flat_full);
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = args->walk->root, .relative = nested,
                   .joined = nested_full);
        if (EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = flat_full))
        {
            EMBED_CALL(found_walk, CargoFoundCtx, .walk = args->walk, .file = flat, .path = whole, .owner_folder = 0);
        }
        else if (EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = nested_full))
        {
            EMBED_CALL(found_walk, CargoFoundCtx, .walk = args->walk, .file = nested, .path = whole, .owner_folder = 1);
        }
    }
    s_cli_cargo_scan.item_count = first;
    s_cli_cargo_scan.name_used = names;
}

// What the find of Cargo's tests carries through the tree's files: the find's args, and the walk of each target
typedef struct
{
    const CliCargoTestsCfg *args;
    CliCargoWalk *walk;
} CargoFilesFound;

// each Cargo.toml of the tree outside the folders the find does not search read, and its targets' tests found
static void cargo_files_found(const FilesEachCfg *view)
{
    static const char *const s_not_searched[4] = {"target", "node_modules", ".git", "build"};
    const CargoFilesFound *const finding = view->context;
    const CliCargoTestsCfg *const args = finding->args;
    CliCargoWalk *const walk = finding->walk;
    const Picked *const files = view->files;
    for (unsigned int index = 0u; index < files->count; index += 1u)
    {
        char manifest_read[PATH_MAX_LEN];
        const char *const manifest =
            EMBED_CALL(cli_files_view_read.at, FilesViewCfg, .view = files, .index = index, .path_out = manifest_read);
        const embed_word length = cellul.len(&(CatenaFinitaCfg){.src = manifest, .cap = POOL_BYTES});
        if (!((length == 10u) &&
              (cellul.eq(&(CatenaFinitaCfg){.src = manifest, .other = "Cargo.toml", .cap = POOL_BYTES}))) &&
            !((length > 10u) && (cellul.eq(&(CatenaFinitaCfg){
                                    .src = manifest + length - 11u, .other = "/Cargo.toml", .cap = POOL_BYTES}))))
        {
            continue;
        }
        int searched = 1;
        for (const char *part = manifest; searched && (*part != '\0');)
        {
            const char *const slash = cellul.chr(&(CatenaFinitaCfg){.src = part, .cap = POOL_BYTES, .byte = '/'});
            const embed_word size = (slash != EMBED_NULL)
                                        ? (embed_word)(slash - part)
                                        : cellul.len(&(CatenaFinitaCfg){.src = part, .cap = POOL_BYTES});
            for (unsigned int skipped = 0u; skipped < 4u; skipped += 1u)
            {
                searched =
                    searched &&
                    !((cellul.len(&(CatenaFinitaCfg){.src = s_not_searched[skipped], .cap = POOL_BYTES}) == size) &&
                      (memor.cmp(&(MemoriaCfg){.src = part, .other = s_not_searched[skipped], .bytes = size}) == 0));
            }
            part += size + ((slash != EMBED_NULL) ? 1u : 0u);
        }
        char manifest_full[PATH_MAX_LEN];
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = args->root, .relative = manifest,
                   .joined = manifest_full);
        unsigned long long size = 0ULL;
        const unsigned char *const bytes =
            searched ? EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = manifest_full,
                                  .size_pointer = &size, .owner = g_cargo_owner)
                     : EMBED_NULL;
        if (bytes == EMBED_NULL)
        {
            continue;
        }
        char package[NAME_MAX_LEN];
        char folder[PATH_MAX_LEN];
        VerbaLinea folder_line = {folder, EMBED_SIZEOF(folder), 0ULL};
        embed_word folder_size = length - 10u;
        folder_size = (embed_word)EMBED_CALL(text_at_size_classes.back_end, TextAtSizeClassesCfg, .text = manifest,
                                             .at = folder_size, .set = "/");
        mmgr_line_put_n(&folder_line, manifest, folder_size);
        mmgr_line_finish(&folder_line);
        const int read =
            EMBED_CALL(json_tree_size.utf8_valid, JsonTreeSizeCfg, .bytes = (const char *)bytes, .size = size) &&
            EMBED_CALL(cli_cargo_tests_internal.cargo_package_name, CliCargoTestsCtx, .text = (const char *)bytes,
                       .size = size, .name = package);
        char package_folder[PATH_MAX_LEN];
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = args->root, .relative = folder,
                   .joined = package_folder);
        unsigned int target_count = 0u;
        const CliCargoFirst *const firsts =
            read ? EMBED_CALL(cli_cargo_tests_text_size_internal.cargo_targets, CliCargoTestsTextSizeCtx,
                              .folder = package_folder, .text = (const char *)bytes, .size = size, .package = package,
                              .count = &target_count)
                 : EMBED_NULL;
        g_platform_guard->buf_release((void *)(embed_word)bytes, g_cargo_owner);
        if (!read)
        {
            continue;
        }
        walk->manifest =
            EMBED_CALL(found_append, CargoFoundCtx, .tests = args->tests, .text = manifest, .length = length);
        walk->package = EMBED_CALL(found_append, CargoFoundCtx, .tests = args->tests, .text = package,
                                   .length = cellul.len(&(CatenaFinitaCfg){.src = package, .cap = POOL_BYTES}));
        walk->seen_count = 0ULL;
        walk->seen_used = 0ULL;
        for (unsigned int target = 0u; target < target_count; target += 1u)
        {
            const CliCargoFirst *const first = &firsts[target];
            char file[PATH_MAX_LEN];
            EMBED_CALL(cli_cargo_tests_a_internal.cargo_join, CliCargoTestsACtx, .a = folder, .b = first->path,
                       .between = "/", .out = file, .capacity = EMBED_SIZEOF(file));
            walk->target = (CliCargoTarget){
                first->type,
                (first->type == CLI_CARGO_LIB)
                    ? EMBED_NULL
                    : EMBED_CALL(found_append, CargoFoundCtx, .tests = args->tests, .text = first->name,
                                 .length = cellul.len(&(CatenaFinitaCfg){.src = first->name, .cap = POOL_BYTES}))};
            EMBED_CALL(found_walk, CargoFoundCtx, .walk = walk, .file = file, .path = "", .owner_folder = 1);
        }
    }
}

void cli_cargo_find(const CliCargoTestsCfg *args)
{
    CliCargoWalk walk = {args->root, args->tests, EMBED_NULL, EMBED_NULL, {0u, EMBED_NULL}, EMBED_NULL, 0ULL,
                         0ULL,       EMBED_NULL,  0ULL,       0ULL};
    CliCargoPiece *piece = args->tests->pieces;
    while (piece != EMBED_NULL)
    {
        CliCargoPiece *const next = piece->next;
        g_platform_guard->buf_release(piece, g_cargo_owner);
        piece = next;
    }
    g_platform_guard->buf_release(args->tests->found, g_cargo_owner);
    *args->tests = (CliCargoTests){EMBED_NULL, 0u, 0u, EMBED_NULL, 0ULL, 0};
    g_platform_guard->buf_release(s_cli_cargo_scan.tokens, g_cargo_owner);
    g_platform_guard->buf_release(s_cli_cargo_scan.items, g_cargo_owner);
    memor.set(&(MemoriaCfg){.dst = &s_cli_cargo_scan, .val = 0, .bytes = EMBED_SIZEOF(s_cli_cargo_scan)});
    // the tests found are the call's own: its caller gives them back as it ends
    args->tests->found = g_platform_guard->temporary_buf_alloc(
        (unsigned long long)CLI_CARGO_FOUND * EMBED_SIZEOF(*args->tests->found), g_cargo_owner);
    args->tests->capacity = (args->tests->found != EMBED_NULL) ? CLI_CARGO_FOUND : 0u;
    const unsigned long long seen_bytes = (unsigned long long)CLI_CARGO_FOUND * EMBED_SIZEOF(*walk.seen);
    char *const seen_cell = g_platform_guard->temporary_buf_alloc(seen_bytes + CLI_CARGO_TEXT, g_cargo_owner);
    if (seen_cell != EMBED_NULL)
    {
        walk.seen = (unsigned long long *)(void *)seen_cell;
        walk.seen_capacity = CLI_CARGO_FOUND;
        walk.seen_text = seen_cell + seen_bytes;
        walk.seen_text_capacity = CLI_CARGO_TEXT;
    }
    CargoFilesFound finding = {args, &walk};
    (void)EMBED_CALL(cli_files_root_paths.each, FilesRootPathsCfg, .root = args->root, .each = cargo_files_found,
                     .context = &finding);
    cli_cargo_firsts_free();
    g_platform_guard->buf_release(seen_cell, g_cargo_owner);
    g_platform_guard->buf_release(s_cli_cargo_scan.tokens, g_cargo_owner);
    g_platform_guard->buf_release(s_cli_cargo_scan.items, g_cargo_owner);
    memor.set(&(MemoriaCfg){.dst = &s_cli_cargo_scan, .val = 0, .bytes = EMBED_SIZEOF(s_cli_cargo_scan)});
}
