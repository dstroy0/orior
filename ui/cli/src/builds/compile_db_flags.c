// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// compile_db_flags.c: the defines, the include folders and the include files that the tree's compilation database
// gives. The code reads them again each time its file changes.
//
// Each entry's `-D` and `/D` words are defines, and the entry's file is a node of the tree. Where every entry under a
// folder gives a define with the same value, the code gives it to that folder, the highest such. An entry's file saves
// the defines that its folder does not give it. A branch inherits the top's defines, then each folder's down to its
// own. The code passes them on in that order, and thus a lower one stands in for one that it inherits.
//
// Each entry's `-iquote`, `-I`, `/I`, `-isystem` and `-idirafter` words are its include folders. The code makes whole
// each folder that the entry names from its own folder. Its `-include` and `/FI` words are the files that the compiler
// includes before its first line. A file that no entry names takes those of the entry nearest it in the tree
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/text/text.h"
#include "compile_db_internal.h"

// A file or folder read: its path from the tree's top, a place among the texts, its defines, and a run among the ids.
// For a file, also its include folders and files, a run among the saved includes
typedef struct
{
    unsigned int path;
    unsigned int first;
    unsigned int count;
    unsigned int include_first;
    unsigned int includes;
} CliDefineNode;
typedef struct CliFlagsReadState CliFlagsReadState;
// the max files, distinct defines, folders, defines of the files and folders together, defines given, and include
// folders and files read. Also the bytes that the code takes for the texts, and the nodes and bytes for the database's
// tree
#define CLI_FLAGS_FILES 65536u
#define CLI_FLAGS_DISTINCT 65536u
#define CLI_FLAGS_FOLDERS 65536u
#define CLI_FLAGS_IDS (1u << 22u)
#define CLI_FLAGS_INPUT (1u << 20u)
#define CLI_FLAGS_INCLUDES (1u << 20u)
#define CLI_FLAGS_TEXT_MORE (64ULL << 10u)
// the bytes of a compilation database a flag takes at the least, and the entries over those a list takes
#define CLI_FLAGS_ENTRY_BYTES 32ULL
#define CLI_FLAGS_ENTRIES_MORE 256ULL

typedef struct
{
    unsigned int max;
    unsigned int at;
    const char *text;
    unsigned long long length;
    const char *name;
    unsigned long long name_length;
    const char *value;
    unsigned long long value_length;
    CliFlagsReadState *read_state;
    unsigned int first;
    unsigned int id;
    const char *define;
    const char *named;
    unsigned int type;
    const Json *json;
    unsigned int entry;
    const char *root;
    char *path_out;
    const CliFlagsReadState *read_state_read;
    const CliDefineNode *node;
    const char *path;
    const CliDefineNode *file;
    unsigned int entries;
    const char *node_text;
    CliDefineEach each;
    void *context;
    const char *one;
    const char *other;
    unsigned long long entries_max;
    const CarcerMovableEntry *cell;
    struct CliFlagsSaved *saved_out;
    const struct CliFlagsSaved *saved_read;
    const char *lists;
    unsigned int *place_out;
} CompileDbFlagsCtx;
EMBED_INLINE unsigned int flags_max(const CompileDbFlagsCtx *args)
{
    // below `max`, which an unsigned int stores
    return (args->entries_max < args->max) ? (unsigned int)args->entries_max : args->max;
}

// what a word awaits the word after it to be: nothing, a define, or an include folder or file of a type
#define CLI_FLAGS_AWAITS_NONE 0u
#define CLI_FLAGS_AWAITS_DEFINE 1u
#define CLI_FLAGS_AWAITS_INCLUDE 2u

// A distinct define: its name and its value, each a place among the texts
typedef struct
{
    unsigned int name;
    unsigned int value;
} CliDefineWord;

// A define given to a node: the node and the define, a place among the texts and a place among the distinct
typedef struct
{
    unsigned int node;
    unsigned int define;
} CliDefineNodeInput;

// An include folder or file of a file: its whole path, a place among the texts, and its type, a CLI_INCLUDE_ one
typedef struct
{
    unsigned int path;
    unsigned int type;
} CliIncludeWord;

// What a read works with and gives back as it ends. That is the folders read, and the ids of the defines of the files
// and the folders. Also the folder of the entry that the read is at.
//
// Then what the last word awaits, the type of an
// include, and whether the cells refused the read. Then the lists that the read positions in a cell of its own. They
// are the texts, the distinct defines and those given. Also the files read with their include runs, and the include
// folders and files
struct CliFlagsReadState
{
    const char *root;
    CliDefineNode *folder;
    unsigned int folders;
    unsigned int folder_capacity;
    unsigned int *id;
    unsigned int ids;
    unsigned int id_capacity;
    const char *directory;
    unsigned int awaiting;
    unsigned int awaited_type;
    int refused;
    VerbaLinea text;
    CliDefineWord *word_text;
    unsigned int words;
    unsigned int word_capacity;
    CliDefineNodeInput *supplied;
    unsigned int givens;
    unsigned int input_capacity;
    CliDefineNode *file;
    unsigned int files;
    unsigned int file_capacity;
    CliIncludeWord *include;
    unsigned int includes;
    unsigned int include_capacity;
};

// The head of the cell of the saved flags. That is the tree, and the database file that the read read with its time.
// Then the count of the distinct defines, those given, the files read, and the include folders and files. Then the
// place of each list in the cell, and the bytes of the texts. The lists and the texts come after the head
typedef struct CliFlagsSaved
{
    char root[PATH_MAX_LEN];
    CliStamped database;
    unsigned int words;
    unsigned int givens;
    unsigned int files;
    unsigned int includes;
    unsigned long long word_at;
    unsigned long long input_at;
    unsigned long long file_at;
    unsigned long long include_at;
    unsigned long long text_at;
    unsigned long long text_used;
} CliFlagsSaved;

// The token of the cell of the saved flags, and 0 where there is none. The atomic word holds the integer of the
// token's address. A reader reads the cell inside a pass of these turnstiles, and no call writes a cell after its
// exchange
static embed_atomic_word s_saved;
static EmbedTurnstiles s_saved_turnstiles;

// the cell of the saved flags as the word holds it now, EMBED_NULL where there is none. The caller is in a pass
static const CarcerMovableEntry *cli_flags_cell(void)
{
    // the atomic word holds the integer of the token's address
    return (const CarcerMovableEntry *)(embed_word)EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg,
                                                              .word = &s_saved);
}

// the head of the cell `cell` read into `saved_out`. The caller is in a pass
EMBED_INLINE void cli_flags_head_read(const CompileDbFlagsCtx *args)
{
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = args->cell, .offset = 0ULL, .dst = args->saved_out, .bytes = EMBED_SIZEOF(*args->saved_out)});
}

// the max bytes of one saved text a reader reads onto the stack
#define CLI_FLAGS_TEXT_BYTES 4096u

// the text at `at` among the texts of the read `read_state_read`, an empty one where it has no texts
EMBED_INLINE const char *cli_flags_text(const CompileDbFlagsCtx *args)
{
    return (args->read_state_read->text.out != EMBED_NULL) ? (args->read_state_read->text.out + args->at) : "";
}

// `length` bytes of `text` put after the saved texts with a zero after them: their place, or JSON_NONE where the
// line is full
EMBED_INLINE unsigned int cli_flags_text_append(const CompileDbFlagsCtx *args)
{
    // the texts read from one database are far under 4 GiB
    const unsigned int at = (unsigned int)args->read_state->text.at;
    mmgr_line_put_n(&args->read_state->text, args->text, args->length);
    mmgr_line_ch(&args->read_state->text, '\0');
    return mmgr_line_ok(&args->read_state->text) ? at : JSON_NONE;
}

// the place among the distinct of the define of `name`, `name_length` bytes, and `value`, `value_length`, put where it
// is new; JSON_NONE where the cells cannot meet it
EMBED_INLINE unsigned int cli_flags_word(const CompileDbFlagsCtx *args)
{
    for (unsigned int at = 0u; at < args->read_state->words; at += 1u)
    {
        const char *const saved_name =
            EMBED_CALL(cli_flags_text, CompileDbFlagsCtx, .read_state_read = args->read_state,
                       .at = args->read_state->word_text[at].name);
        const char *const saved_value =
            EMBED_CALL(cli_flags_text, CompileDbFlagsCtx, .read_state_read = args->read_state,
                       .at = args->read_state->word_text[at].value);
        if ((cellul.len(&(CatenaFinitaCfg){.src = saved_name, .cap = POOL_BYTES}) == args->name_length) &&
            EMBED_CALL(text_size_one.same, TextSizeOneCfg, .one = saved_name, .other_pointer = args->name,
                       .size = args->name_length) &&
            (cellul.len(&(CatenaFinitaCfg){.src = saved_value, .cap = POOL_BYTES}) == args->value_length) &&
            EMBED_CALL(text_size_one.same, TextSizeOneCfg, .one = saved_value, .other_pointer = args->value,
                       .size = args->value_length))
        {
            return at;
        }
    }
    const unsigned int named =
        (args->read_state->words < args->read_state->word_capacity)
            ? EMBED_CALL(cli_flags_text_append, CompileDbFlagsCtx, .read_state = args->read_state, .text = args->name,
                         .length = args->name_length)
            : JSON_NONE;
    const unsigned int valued =
        (named != JSON_NONE) ? EMBED_CALL(cli_flags_text_append, CompileDbFlagsCtx, .read_state = args->read_state,
                                          .text = args->value, .length = args->value_length)
                             : JSON_NONE;
    if (valued == JSON_NONE)
    {
        return JSON_NONE;
    }
    args->read_state->word_text[args->read_state->words] = (CliDefineWord){named, valued};
    args->read_state->words += 1u;
    return args->read_state->words - 1u;
}

// the define `id` put after the ids of the run that begins at `first`. It stands in for a define of the same name that
// the run holds
EMBED_INLINE void cli_flags_id_append(const CompileDbFlagsCtx *args)
{
    const char *const name = EMBED_CALL(cli_flags_text, CompileDbFlagsCtx, .read_state_read = args->read_state,
                                        .at = args->read_state->word_text[args->id].name);
    for (unsigned int at = args->first; at < args->read_state->ids; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){
                .src = EMBED_CALL(cli_flags_text, CompileDbFlagsCtx, .read_state_read = args->read_state,
                                  .at = args->read_state->word_text[args->read_state->id[at]].name),
                .other = name,
                .cap = POOL_BYTES}))
        {
            args->read_state->id[at] = args->id;
            return;
        }
    }
    if (args->read_state->ids >= args->read_state->id_capacity)
    {
        args->read_state->refused = 1;
        return;
    }
    args->read_state->id[args->read_state->ids] = args->id;
    args->read_state->ids += 1u;
}

// a define, `NAME`, `NAME=VALUE` or `NAME(PARAMS)=BODY`, `length` bytes, put among the entry's ids, its value `1`
// where the word gives none
EMBED_INLINE void cli_flags_define(const CompileDbFlagsCtx *args)
{
    unsigned long long name_length = 0ULL;
    name_length = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = args->define, .at = name_length,
                             .size = args->length, .set = "=");
    const int valued = name_length < args->length;
    unsigned int id;
    if (name_length != 0ULL)
    {
        id = EMBED_CALL(cli_flags_word, CompileDbFlagsCtx, .read_state = args->read_state, .name = args->define,
                        .name_length = name_length, .value = valued ? (args->define + name_length + 1u) : "1",
                        .value_length = valued ? (args->length - name_length - 1ULL) : 1ULL);
    }
    else
    {
        id = JSON_NONE;
    }
    if (id != JSON_NONE)
    {
        EMBED_CALL(cli_flags_id_append, CompileDbFlagsCtx, .read_state = args->read_state,
                   .first = args->read_state->file[args->read_state->files].first, .id = id);
    }
}

// an include folder or file of the entry, `length` bytes, of `type`, put after the entry's others. Where the entry
// names it from its own folder, the code makes it whole from that folder. The code makes its slashes `/`
EMBED_INLINE void cli_flags_include(const CompileDbFlagsCtx *args)
{
    if ((args->length == 0ULL) || (args->length >= PATH_MAX_LEN))
    {
        return;
    }
    char supplied[PATH_MAX_LEN];
    memor.cpy(&(MemoriaCfg){.dst = supplied, .src = args->named, .bytes = (embed_word)args->length});
    supplied[args->length] = '\0';
    char whole[PATH_MAX_LEN];
    const int is_absolute = EMBED_CALL(path_internal.top, CommandLinePathCtx, .path = supplied) != 0ULL;
    if (is_absolute || (args->read_state->directory == EMBED_NULL))
    {
        memor.cpy(&(MemoriaCfg){.dst = whole, .src = supplied, .bytes = (embed_word)args->length + 1u});
    }
    else
    {
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = args->read_state->directory, .relative = supplied,
                   .joined = whole);
    }
    EMBED_CALL(text_size_from.swap, TextSizeFromCfg, .text_out = whole,
               .size = cellul.len(&(CatenaFinitaCfg){.src = whole, .cap = POOL_BYTES}), .from = '\\', .to = '/');
    const unsigned int put =
        (args->read_state->includes < args->read_state->include_capacity)
            ? EMBED_CALL(cli_flags_text_append, CompileDbFlagsCtx, .read_state = args->read_state, .text = whole,
                         .length = cellul.len(&(CatenaFinitaCfg){.src = whole, .cap = POOL_BYTES}))
            : JSON_NONE;
    if (put == JSON_NONE)
    {
        args->read_state->refused = 1;
        return;
    }
    args->read_state->include[args->read_state->includes] = (CliIncludeWord){put, args->type};
    args->read_state->includes += 1u;
}

// One flag of a command line: the flag's text, its length, and the type of include it gives, JSON_NONE for a
// define
typedef struct
{
    const char *flag;
    unsigned long long length;
    unsigned int type;
} CliFlagWord;

// the flags read, longest first where one begins another
static const CliFlagWord s_flags[] = {
    {"-idirafter", 10ULL, CLI_INCLUDE_AFTER},
    {"-isystem", 8ULL, CLI_INCLUDE_SYSTEM},
    {"-include", 8ULL, CLI_INCLUDE_FORCED},
    {"-iquote", 7ULL, CLI_INCLUDE_QUOTE},
    {"/FI", 3ULL, CLI_INCLUDE_FORCED},
    {"-I", 2ULL, CLI_INCLUDE_FOLDER},
    {"/I", 2ULL, CLI_INCLUDE_FOLDER},
    {"-D", 2ULL, JSON_NONE},
    {"/D", 2ULL, JSON_NONE},
};

// One word of an entry's command line, read. A flag alone waits for what it gives in the word after it. That word,
// or a flag joined to what it gives, is a define or an include folder or file of the entry
static void cli_flags_word_read(const EachWordSizeCfg *args)
{
    unsigned long long size = args->size;
    CliFlagsReadState *const read_state = (CliFlagsReadState *)args->context;
    if (read_state->awaiting != CLI_FLAGS_AWAITS_NONE)
    {
        const unsigned int awaited = read_state->awaiting;
        read_state->awaiting = CLI_FLAGS_AWAITS_NONE;
        if (awaited == CLI_FLAGS_AWAITS_DEFINE)
        {
            EMBED_CALL(cli_flags_define, CompileDbFlagsCtx, .read_state = read_state, .define = args->word_text,
                       .length = size);
        }
        else
        {
            EMBED_CALL(cli_flags_include, CompileDbFlagsCtx, .read_state = read_state, .named = args->word_text,
                       .length = size, .type = read_state->awaited_type);
        }
        return;
    }
    for (unsigned int at = 0u; at < (EMBED_SIZEOF(s_flags) / EMBED_SIZEOF(s_flags[0])); at += 1u)
    {
        const CliFlagWord *const flag = &s_flags[at];
        if ((size < flag->length) || !EMBED_CALL(text_size_one.same, TextSizeOneCfg, .one = args->word_text,
                                                 .other_pointer = flag->flag, .size = flag->length))
        {
            continue;
        }
        if (size == flag->length)
        {
            read_state->awaiting = (flag->type == JSON_NONE) ? CLI_FLAGS_AWAITS_DEFINE : CLI_FLAGS_AWAITS_INCLUDE;
            read_state->awaited_type = flag->type;
        }
        else if (flag->type == JSON_NONE)
        {
            EMBED_CALL(cli_flags_define, CompileDbFlagsCtx, .read_state = read_state,
                       .define = args->word_text + flag->length, .length = size - flag->length);
        }
        else
        {
            EMBED_CALL(cli_flags_include, CompileDbFlagsCtx, .read_state = read_state,
                       .named = args->word_text + flag->length, .length = size - flag->length, .type = flag->type);
        }
        return;
    }
}

// the path of the entry's file from the tree's top into `path`, with its slashes made `/`, sized for PATH_MAX_LEN.
// Returns 1, or 0 where the entry names no file inside the tree
EMBED_INLINE int cli_flags_file_get(const CompileDbFlagsCtx *args)
{
    const Json *json = args->json;
    const char *root = args->root;
    unsigned long long size = 0ULL;
    const char *const file = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                                        .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                           .json_read = json, .object = args->entry, .name = "file"),
                                        .length_pointer = &size);
    const char *const directory =
        EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                   .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                      .object = args->entry, .name = "directory"),
                   .length_pointer = EMBED_NULL);
    if ((file == EMBED_NULL) || (size >= PATH_MAX_LEN))
    {
        return 0;
    }
    char named[PATH_MAX_LEN];
    memor.cpy(&(MemoriaCfg){.dst = named, .src = file, .bytes = (embed_word)size});
    named[size] = '\0';
    char joined[PATH_MAX_LEN];
    const int whole = EMBED_CALL(path_internal.top, CommandLinePathCtx, .path = named) != 0ULL;
    if (whole || (directory == EMBED_NULL))
    {
        memor.cpy(&(MemoriaCfg){.dst = joined, .src = named, .bytes = (embed_word)size + 1u});
    }
    else
    {
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = directory, .relative = named, .joined = joined);
    }
    char top[PATH_MAX_LEN];
    const unsigned long long top_length = cellul.len(&(CatenaFinitaCfg){.src = root, .cap = POOL_BYTES});
    memor.cpy(&(MemoriaCfg){.dst = top, .src = root, .bytes = (embed_word)top_length + 1u});
    EMBED_CALL(text_size_from.swap, TextSizeFromCfg, .text_out = joined,
               .size = cellul.len(&(CatenaFinitaCfg){.src = joined, .cap = POOL_BYTES}), .from = '\\', .to = '/');
    for (unsigned long long at = 0ULL; at < top_length; at += 1ULL)
    {
        top[at] = (top[at] == '\\') ? '/' : top[at];
    }
    if (!EMBED_CALL(text_size_one.same, TextSizeOneCfg, .one = joined, .other_pointer = top, .size = top_length) ||
        (joined[top_length] != '/'))
    {
        return 0;
    }
    const unsigned long long length =
        cellul.len(&(CatenaFinitaCfg){.src = joined + top_length + 1u, .cap = POOL_BYTES});
    memor.cpy(&(MemoriaCfg){.dst = args->path_out, .src = joined + top_length + 1u, .bytes = (embed_word)length + 1u});
    return 1;
}

// whether the run of `node` holds the define `id`
EMBED_INLINE int cli_flags_holds(const CompileDbFlagsCtx *args)
{
    for (unsigned int at = args->node->first; at < (args->node->first + args->node->count); at += 1u)
    {
        if (args->read_state_read->id[at] == args->id)
        {
            return 1;
        }
    }
    return 0;
}

// the folder `path`, `length` bytes, made to hold the defines of `file` with those that it had. It keeps each define
// that it had and that `file` also saves, and where it is new, a copy of `file`'s. Returns its place, or JSON_NONE
// where the cells cannot meet it
EMBED_INLINE unsigned int cli_flags_folder_intersect(const CompileDbFlagsCtx *args)
{
    for (unsigned int at = 0u; at < args->read_state->folders; at += 1u)
    {
        const char *const saved = EMBED_CALL(cli_flags_text, CompileDbFlagsCtx, .read_state_read = args->read_state,
                                             .at = args->read_state->folder[at].path);
        if ((cellul.len(&(CatenaFinitaCfg){.src = saved, .cap = POOL_BYTES}) != args->length) ||
            !EMBED_CALL(text_size_one.same, TextSizeOneCfg, .one = saved, .other_pointer = args->path,
                        .size = args->length))
        {
            continue;
        }
        CliDefineNode *const folder = &args->read_state->folder[at];
        unsigned int inner_saved = 0u;
        for (unsigned int each = 0u; each < folder->count; each += 1u)
        {
            const unsigned int id = args->read_state->id[folder->first + each];
            if (EMBED_CALL(cli_flags_holds, CompileDbFlagsCtx, .read_state_read = args->read_state, .node = args->file,
                           .id = id))
            {
                args->read_state->id[folder->first + inner_saved] = id;
                inner_saved += 1u;
            }
        }
        folder->count = inner_saved;
        return at;
    }
    const unsigned int named =
        (args->read_state->folders < args->read_state->folder_capacity)
            ? EMBED_CALL(cli_flags_text_append, CompileDbFlagsCtx, .read_state = args->read_state, .text = args->path,
                         .length = args->length)
            : JSON_NONE;
    if (named == JSON_NONE)
    {
        return JSON_NONE;
    }
    const unsigned int first = args->read_state->ids;
    for (unsigned int each = 0u; each < args->file->count; each += 1u)
    {
        EMBED_CALL(cli_flags_id_append, CompileDbFlagsCtx, .read_state = args->read_state, .first = first,
                   .id = args->read_state->id[args->file->first + each]);
    }
    args->read_state->folder[args->read_state->folders] =
        (CliDefineNode){named, first, args->read_state->ids - first, 0u, 0u};
    args->read_state->folders += 1u;
    return args->read_state->folders - 1u;
}

// the folder that holds the file or folder `path`, its place among those read, JSON_NONE for the top's own
EMBED_INLINE unsigned int cli_flags_parent(const CompileDbFlagsCtx *args)
{
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = POOL_BYTES});
    if (length == 0ULL)
    {
        return JSON_NONE;
    }
    unsigned long long cut = length;
    cut = EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = args->path, .at = cut, .set = "/");
    const unsigned long long parent = (cut > 0ULL) ? (cut - 1ULL) : 0ULL;
    for (unsigned int at = 0u; at < args->read_state_read->folders; at += 1u)
    {
        const char *const saved =
            EMBED_CALL(cli_flags_text, CompileDbFlagsCtx, .read_state_read = args->read_state_read,
                       .at = args->read_state_read->folder[at].path);
        if ((cellul.len(&(CatenaFinitaCfg){.src = saved, .cap = POOL_BYTES}) == parent) &&
            EMBED_CALL(text_size_one.same, TextSizeOneCfg, .one = saved, .other_pointer = args->path, .size = parent))
        {
            return at;
        }
    }
    return JSON_NONE;
}

// the defines of `node` its folder does not give it, given to it
EMBED_INLINE void cli_flags_input_append(const CompileDbFlagsCtx *args)
{
    const unsigned int parent =
        EMBED_CALL(cli_flags_parent, CompileDbFlagsCtx, .read_state_read = args->read_state,
                   .path = EMBED_CALL(cli_flags_text, CompileDbFlagsCtx, .read_state_read = args->read_state,
                                      .at = args->node->path));
    for (unsigned int each = 0u; each < args->node->count; each += 1u)
    {
        const unsigned int id = args->read_state->id[args->node->first + each];
        if ((parent != JSON_NONE) && EMBED_CALL(cli_flags_holds, CompileDbFlagsCtx, .read_state_read = args->read_state,
                                                .node = &args->read_state->folder[parent], .id = id))
        {
            continue;
        }
        if (args->read_state->givens >= args->read_state->input_capacity)
        {
            args->read_state->refused = 1;
            return;
        }
        args->read_state->supplied[args->read_state->givens] = (CliDefineNodeInput){args->node->path, id};
        args->read_state->givens += 1u;
    }
}

// each text of the array `entries` of `json`, an entry's arguments, read into `read_state` as one word of its command
EMBED_INLINE void cli_flags_arguments_read(const CompileDbFlagsCtx *args)
{
    const Json *const json = args->json;
    for (unsigned int word_text = 0u;
         EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = json, .array = args->entries,
                    .index = word_text) != JSON_NONE;
         word_text += 1u)
    {
        unsigned long long size = 0ULL;
        const char *const text =
            EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                       .node = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = json,
                                          .array = args->entries, .index = word_text),
                       .length_pointer = &size);
        if (text != EMBED_NULL)
        {
            EMBED_CALL(cli_flags_word_read, EachWordSizeCfg, .context = args->read_state, .word_text = text,
                       .size = size);
        }
    }
}

// the entries of the database read into the files of the read, each with its defines and include folders and
// files. The read passes over an entry of a file that it read before
EMBED_INLINE void cli_flags_entries(const CompileDbFlagsCtx *args)
{
    const Json *json = args->json;
    for (unsigned int item = 0u; !args->read_state->refused &&
                                 (EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = json,
                                             .array = args->entries, .index = item) != JSON_NONE);
         item += 1u)
    {
        const unsigned int entry = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = json,
                                              .array = args->entries, .index = item);
        char path[PATH_MAX_LEN];
        if (!EMBED_CALL(cli_flags_file_get, CompileDbFlagsCtx, .json = json, .entry = entry,
                        .root = args->read_state->root, .path_out = path))
        {
            continue;
        }
        const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = POOL_BYTES});
        int seen = 0;
        for (unsigned int at = 0u; !seen && (at < args->read_state->files); at += 1u)
        {
            seen = cellul.eq(&(CatenaFinitaCfg){.src = EMBED_CALL(cli_flags_text, CompileDbFlagsCtx,
                                                                  .read_state_read = args->read_state,
                                                                  .at = args->read_state->file[at].path),
                                                .other = path,
                                                .cap = POOL_BYTES});
        }
        const unsigned int named = (!seen && (args->read_state->files < args->read_state->file_capacity))
                                       ? EMBED_CALL(cli_flags_text_append, CompileDbFlagsCtx,
                                                    .read_state = args->read_state, .text = path, .length = length)
                                       : JSON_NONE;
        if (named == JSON_NONE)
        {
            continue;
        }
        args->read_state->file[args->read_state->files] =
            (CliDefineNode){named, args->read_state->ids, 0u, args->read_state->includes, 0u};
        args->read_state->awaiting = CLI_FLAGS_AWAITS_NONE;
        args->read_state->directory =
            EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                       .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                          .object = entry, .name = "directory"),
                       .length_pointer = EMBED_NULL);
        const unsigned int arguments = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                                  .object = entry, .name = "arguments");
        if (EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json, .node = arguments,
                       .type = CFG_JSON_ARRAY))
        {
            EMBED_CALL(cli_flags_arguments_read, CompileDbFlagsCtx, .json = json, .entries = arguments,
                       .read_state = args->read_state);
        }
        else
        {
            unsigned long long size = 0ULL;
            const char *const command =
                EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                           .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                              .object = entry, .name = "command"),
                           .length_pointer = &size);
            if (command != EMBED_NULL)
            {
                EMBED_CALL(cli_compile_db_text_internal.compile_words_each, CliCompileDbTextCtx, .text = command,
                           .length = size, .each = cli_flags_word_read, .context = args->read_state);
            }
        }
        args->read_state->file[args->read_state->files].count =
            args->read_state->ids - args->read_state->file[args->read_state->files].first;
        args->read_state->file[args->read_state->files].includes =
            args->read_state->includes - args->read_state->file[args->read_state->files].include_first;
        args->read_state->files += 1u;
    }
}

// each file's folders, from the one that holds it up to the top's own, made to hold the defines that every file under
// each holds. Then the defines given: for each folder, those that the folder above it does not give it, and the same
// for each file
EMBED_INLINE void cli_flags_lift(const CompileDbFlagsCtx *args)
{
    for (unsigned int at = 0u; !args->read_state->refused && (at < args->read_state->files); at += 1u)
    {
        const CliDefineNode file = args->read_state->file[at];
        // the file's path copied out of the saved texts, which move when the code puts the folders' paths after them
        char path[PATH_MAX_LEN];
        const char *const saved =
            EMBED_CALL(cli_flags_text, CompileDbFlagsCtx, .read_state_read = args->read_state, .at = file.path);
        const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = saved, .cap = POOL_BYTES});
        memor.cpy(&(MemoriaCfg){.dst = path, .src = saved, .bytes = (embed_word)size + 1u});
        unsigned long long cut = size;
        int done = 0;
        while (!done)
        {
            cut = EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = path, .at = cut, .set = "/");
            const unsigned long long length = (cut > 0ULL) ? (cut - 1ULL) : 0ULL;
            args->read_state->refused |=
                EMBED_CALL(cli_flags_folder_intersect, CompileDbFlagsCtx, .read_state = args->read_state, .path = path,
                           .length = length, .file = &file) == JSON_NONE;
            done = (cut == 0ULL) || args->read_state->refused;
            cut = length;
        }
    }
    for (unsigned int at = 0u; !args->read_state->refused && (at < args->read_state->folders); at += 1u)
    {
        EMBED_CALL(cli_flags_input_append, CompileDbFlagsCtx, .read_state = args->read_state,
                   .node = &args->read_state->folder[at]);
    }
    for (unsigned int at = 0u; !args->read_state->refused && (at < args->read_state->files); at += 1u)
    {
        EMBED_CALL(cli_flags_input_append, CompileDbFlagsCtx, .read_state = args->read_state,
                   .node = &args->read_state->file[at]);
    }
}

// The head `saved_read` and the lists `lists` after it put in a new cell, and the new cell exchanged for the one in
// place. The passes before the exchange drain, and then the old cell goes back. EMBED_NULL lists put the head alone. 1,
// or 0 where the cells cannot meet the new cell
EMBED_INLINE int cli_flags_put(const CompileDbFlagsCtx *args)
{
    const CliFlagsSaved *const saved = args->saved_read;
    const unsigned long long end = saved->text_at + saved->text_used;
    const CarcerMovableEntry *const cell = g_platform_guard->movable_buf_alloc(end + 1ULL, g_compile_owner);
    const char zero = '\0';
    if ((cell == EMBED_NULL) ||
        !g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = cell, .offset = 0ULL, .src = saved, .bytes = EMBED_SIZEOF(*saved)}) ||
        ((args->lists != EMBED_NULL) &&
         !g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
             .cell = cell, .offset = EMBED_SIZEOF(*saved), .src = args->lists, .bytes = end - EMBED_SIZEOF(*saved)})) ||
        !g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = cell, .offset = end, .src = &zero, .bytes = 1ULL}))
    {
        (void)g_platform_guard->movable_buf_release(cell, g_compile_owner);
        return 0;
    }
    // the token goes through the atomic word as the integer of its address
    const CarcerMovableEntry *const before = (const CarcerMovableEntry *)(embed_word)EMBED_CALL(
        embed_atomic_word_exchange, EmbedAtomicWordExchangeCfg, .word = &s_saved,
        .value = (embed_atomic_word_value)(embed_word)cell);
    EMBED_CALL(embed_turnstiles_drain, EmbedTurnstilesDrainCfg, &s_saved_turnstiles);
    (void)g_platform_guard->movable_buf_release(before, g_compile_owner);
    return 1;
}

// The database of the tree at `root` read into a new cell of saved flags. The read runs where the cell in place is not
// of this tree and this database at the same time. The read takes the tree's own database, or the one that the code
// gathers from its builds. 1 where a cell of the tree is in place, or 0 where the cells cannot meet the read. The
// caller is in no pass
static int cli_flags_read(const CompileDbFlagsCtx *args)
{
    const char *root = args->root;
    CliDatabase database;
    (void)EMBED_CALL(cli_compile_db_root_database.refresh, CliCompileDbRootDatabaseCfg, .root = root,
                     .database = &database);
    CliInputs inputs = {0, EMBED_NULL, 0u, 0u};
    EMBED_CALL(cli_compile_db_inputs_internal.compile_inputs, CliCompileDbInputsCtx, .root = root, .inputs = &inputs);
    char path[PATH_MAX_LEN];
    if (inputs.own)
    {
        memor.cpy(&(MemoriaCfg){.dst = path, .src = inputs.file[0].path, .bytes = PATH_MAX_LEN});
    }
    else
    {
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = root, .relative = CLI_COMPILE_WRITTEN, .joined = path);
    }
    g_platform_guard->buf_release(inputs.file, g_compile_owner);
    inputs = (CliInputs){0, EMBED_NULL, 0u, 0u};
    CliStamped stamped = {"", 0ULL};
    const int there = EMBED_CALL(cli_compile_db_path_stamped_internal.compile_stamp, CliCompileDbPathStampedCtx,
                                 .path = path, .stamped = &stamped);
    CliFlagsSaved saved = {.words = 0u};
    // Explicit cast carries the address of a local of this thread as the place that the pass enters at
    const unsigned int place = EMBED_CALL(embed_turnstile_enter, EmbedTurnstileEnterCfg, &s_saved_turnstiles,
                                          (embed_atomic_uptr_value)(embed_word)&saved);
    const CarcerMovableEntry *const now = cli_flags_cell();
    if (now != EMBED_NULL)
    {
        EMBED_CALL(cli_flags_head_read, CompileDbFlagsCtx, .cell = now, .saved_out = &saved);
    }
    const int same =
        (now != EMBED_NULL) && cellul.eq(&(CatenaFinitaCfg){.src = saved.root, .other = root, .cap = POOL_BYTES}) &&
        cellul.eq(&(CatenaFinitaCfg){.src = saved.database.path, .other = stamped.path, .cap = POOL_BYTES}) &&
        (saved.database.time == stamped.time);
    EMBED_CALL(embed_turnstile_leave, EmbedTurnstileLeaveCfg, &s_saved_turnstiles, place);
    if (same)
    {
        return 1;
    }
    saved = (CliFlagsSaved){.database = stamped,
                            .word_at = EMBED_SIZEOF(saved),
                            .input_at = EMBED_SIZEOF(saved),
                            .file_at = EMBED_SIZEOF(saved),
                            .include_at = EMBED_SIZEOF(saved),
                            .text_at = EMBED_SIZEOF(saved)};
    memor.cpy(&(MemoriaCfg){
        .dst = saved.root, .src = root, .bytes = cellul.len(&(CatenaFinitaCfg){.src = root, .cap = POOL_BYTES}) + 1u});
    unsigned long long database_size = 0ULL;
    if (!there ||
        !EMBED_CALL(path_size_internal.file_size, PathSizeCtx, .path = stamped.path, .size_pointer = &database_size))
    {
        // a tree with no database has a head with no lists
        return EMBED_CALL(cli_flags_put, CompileDbFlagsCtx, .saved_read = &saved, .lists = EMBED_NULL);
    }
    // the flags' texts are among the database's own bytes, and a list takes at max an entry for each bytes of a flag
    const unsigned long long entries_max = (database_size / CLI_FLAGS_ENTRY_BYTES) + CLI_FLAGS_ENTRIES_MORE;
    const unsigned long long text_capacity = database_size + CLI_FLAGS_TEXT_MORE;
    const unsigned int word_capacity =
        EMBED_CALL(flags_max, CompileDbFlagsCtx, .max = CLI_FLAGS_DISTINCT, .entries_max = entries_max);
    const unsigned int input_capacity =
        EMBED_CALL(flags_max, CompileDbFlagsCtx, .max = CLI_FLAGS_INPUT, .entries_max = entries_max);
    const unsigned int file_capacity =
        EMBED_CALL(flags_max, CompileDbFlagsCtx, .max = CLI_FLAGS_FILES, .entries_max = entries_max);
    const unsigned int include_capacity =
        EMBED_CALL(flags_max, CompileDbFlagsCtx, .max = CLI_FLAGS_INCLUDES, .entries_max = entries_max);
    const unsigned long long word_bytes = (unsigned long long)word_capacity * EMBED_SIZEOF(CliDefineWord);
    const unsigned long long input_bytes = (unsigned long long)input_capacity * EMBED_SIZEOF(CliDefineNodeInput);
    const unsigned long long file_bytes = (unsigned long long)file_capacity * EMBED_SIZEOF(CliDefineNode);
    const unsigned long long include_bytes = (unsigned long long)include_capacity * EMBED_SIZEOF(CliIncludeWord);
    // the code lays the lists and the texts in a cell of this call, then writes them into a movable cell. That cell
    // stands until the tree or its database changes
    char *const lists = g_platform_guard->temporary_buf_alloc(
        word_bytes + input_bytes + file_bytes + include_bytes + text_capacity, g_compile_owner);
    if (lists == EMBED_NULL)
    {
        return 0;
    }
    CliFlagsReadState read_state = {.root = root, .awaiting = CLI_FLAGS_AWAITS_NONE};
    read_state.word_text = (CliDefineWord *)(void *)lists;
    read_state.word_capacity = word_capacity;
    read_state.supplied = (CliDefineNodeInput *)(void *)(lists + word_bytes);
    read_state.input_capacity = input_capacity;
    read_state.file = (CliDefineNode *)(void *)(lists + word_bytes + input_bytes);
    read_state.file_capacity = file_capacity;
    read_state.include = (CliIncludeWord *)(void *)(lists + word_bytes + input_bytes + file_bytes);
    read_state.include_capacity = include_capacity;
    read_state.text = (VerbaLinea){lists + word_bytes + input_bytes + file_bytes + include_bytes, text_capacity, 0ULL};
    Json json;
    char unread_text[NAME_MAX_LEN];
    VerbaLinea unread = {unread_text, EMBED_SIZEOF(unread_text), 0ULL};
    const unsigned int entries =
        EMBED_CALL(json_tree_err_msg.json_file_alloc, JsonTreeErrMsgCfg, .json = &json, .path = stamped.path,
                   .nodes_more = 0u, .text_more = 0ULL, .err_msg = &unread, .owner = g_compile_owner);
    const unsigned int folder_capacity =
        EMBED_CALL(flags_max, CompileDbFlagsCtx, .max = CLI_FLAGS_FOLDERS, .entries_max = entries_max);
    const unsigned int id_capacity =
        EMBED_CALL(flags_max, CompileDbFlagsCtx, .max = CLI_FLAGS_IDS, .entries_max = entries_max);
    const unsigned long long folder_bytes = (unsigned long long)folder_capacity * EMBED_SIZEOF(CliDefineNode);
    char *const work = g_platform_guard->temporary_buf_alloc(
        folder_bytes + ((unsigned long long)id_capacity * EMBED_SIZEOF(unsigned int)), g_compile_owner);
    if (work != EMBED_NULL)
    {
        read_state.folder = (CliDefineNode *)(void *)work;
        read_state.folder_capacity = folder_capacity;
        read_state.id = (unsigned int *)(void *)(work + folder_bytes);
        read_state.id_capacity = id_capacity;
    }
    if (EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &json, .node = entries,
                   .type = CFG_JSON_ARRAY))
    {
        EMBED_CALL(cli_flags_entries, CompileDbFlagsCtx, .read_state = &read_state, .json = &json, .entries = entries);
        EMBED_CALL(cli_flags_lift, CompileDbFlagsCtx, .read_state = &read_state);
    }
    g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&json),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    g_platform_guard->buf_release(work, g_compile_owner);
    // the head counts the lists as the read positioned them, and gives the place of each list in the new cell
    saved.words = read_state.words;
    saved.givens = read_state.givens;
    saved.files = read_state.files;
    saved.includes = read_state.includes;
    saved.word_at = EMBED_SIZEOF(saved);
    saved.input_at = saved.word_at + word_bytes;
    saved.file_at = saved.input_at + input_bytes;
    saved.include_at = saved.file_at + file_bytes;
    saved.text_at = saved.include_at + include_bytes;
    saved.text_used = read_state.text.at;
    const int put = EMBED_CALL(cli_flags_put, CompileDbFlagsCtx, .saved_read = &saved, .lists = lists);
    g_platform_guard->buf_release(lists, g_compile_owner);
    return put;
}

// The saved flags of the tree at `root` read where they are not in place, and a pass entered. The result is the cell,
// with its head in `saved_out` and the place of the pass in `place_out`. The caller leaves the pass after its last read
// of the cell. EMBED_NULL where the cells cannot meet the read, and then the caller is in no pass. A cell of another
// tree starts the read again
static const CarcerMovableEntry *cli_flags_entered(const CompileDbFlagsCtx *args)
{
    for (;;)
    {
        if (!EMBED_CALL(cli_flags_read, CompileDbFlagsCtx, .root = args->root))
        {
            return EMBED_NULL;
        }
        // Explicit cast carries the address of a local of the caller as the place that the pass enters at
        *args->place_out = EMBED_CALL(embed_turnstile_enter, EmbedTurnstileEnterCfg, &s_saved_turnstiles,
                                      (embed_atomic_uptr_value)(embed_word)args->place_out);
        const CarcerMovableEntry *const cell = cli_flags_cell();
        if (cell != EMBED_NULL)
        {
            EMBED_CALL(cli_flags_head_read, CompileDbFlagsCtx, .cell = cell, .saved_out = args->saved_out);
            if (cellul.eq(&(CatenaFinitaCfg){.src = args->saved_out->root, .other = args->root, .cap = POOL_BYTES}))
            {
                return cell;
            }
        }
        EMBED_CALL(embed_turnstile_leave, EmbedTurnstileLeaveCfg, &s_saved_turnstiles, *args->place_out);
    }
}

// the define of the `-D` word's `name`, `NAME` or `NAME(PARAMS)`, and `value`, given to `node`, passed to `each`. A
// name with brackets takes arguments, and its parameters are the names between commas within them, with the white space
// about each left off. A `...` among them takes the arguments past them
EMBED_INLINE void cli_flags_define_dispatch(const CompileDbFlagsCtx *args)
{
    char named[NAME_MAX_LEN];
    char params[NAME_MAX_LEN];
    CliDefineInput define = {named, 0, {EMBED_NULL}, 0u, 0, args->value, args->node_text};
    const unsigned long long at =
        EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = args->name, .at = 0ULL,
                   .size = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = POOL_BYTES}), .set = "(");
    const unsigned long long copied = (at < EMBED_SIZEOF(named)) ? at : (EMBED_SIZEOF(named) - 1u);
    memor.cpy(&(MemoriaCfg){.dst = named, .src = args->name, .bytes = (embed_word)copied});
    named[copied] = '\0';
    define.called = (at < EMBED_SIZEOF(named)) && (args->name[at] == '(');
    unsigned long long put = 0ULL;
    const char *from = define.called ? (args->name + at + 1u) : "";
    while ((*from != '\0') && (*from != ')') && (define.params < CLI_DEFINE_PARAMS))
    {
        from += EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = from, .at = 0ULL,
                           .size = cellul.len(&(CatenaFinitaCfg){.src = from, .cap = POOL_BYTES}), .set = " \t");
        const char *to = from;
        to += EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = to, .at = 0ULL,
                         .size = cellul.len(&(CatenaFinitaCfg){.src = to, .cap = POOL_BYTES}), .set = ",) \t");
        // a parameter's name lies between its separators, its end at or past its start
        const unsigned long long length = (unsigned long long)(to - from);
        const int rest = (length == 3ULL) && EMBED_CALL(text_size_one.same, TextSizeOneCfg, .one = from,
                                                        .other_pointer = "...", .size = 3ULL);
        if ((length != 0ULL) && !rest && ((put + length + 1u) < EMBED_SIZEOF(params)))
        {
            memor.cpy(&(MemoriaCfg){.dst = params + put, .src = from, .bytes = (embed_word)length});
            params[put + length] = '\0';
            define.param[define.params] = params + put;
            define.params += 1u;
            put += length + 1u;
        }
        define.rest |= rest;
        to += EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = to, .at = 0ULL,
                         .size = cellul.len(&(CatenaFinitaCfg){.src = to, .cap = POOL_BYTES}), .set = " \t");
        from = (*to == ',') ? (to + 1) : to;
    }
    EMBED_CALL(args->each, CliDefineEachCfg, .context = args->context, .define = &define);
}

void cli_compile_db_defines_get(const CliCompileDbRootCfg *args)
{
    CliFlagsSaved saved = {.words = 0u};
    unsigned int place = 0u;
    const CarcerMovableEntry *const cell =
        EMBED_CALL(cli_flags_entered, CompileDbFlagsCtx, .root = args->root, .saved_out = &saved, .place_out = &place);
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = POOL_BYTES});
    // the top's own, then each folder's down to the branch's own, each node a cut of the path at a slash or its end
    unsigned long long cut = 0ULL;
    for (int done = 0; !done && (cell != EMBED_NULL);)
    {
        for (unsigned int at = 0u; at < saved.givens; at += 1u)
        {
            CliDefineNodeInput given = {0u, 0u};
            (void)g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = cell,
                                    .offset = saved.input_at + ((unsigned long long)at * EMBED_SIZEOF(given)),
                                    .dst = &given,
                                    .bytes = EMBED_SIZEOF(given)});
            char node[CLI_FLAGS_TEXT_BYTES];
            const unsigned long long node_length = g_platform_guard->movable_buf_measure(&(CarcerMovableCfg){
                .cell = cell, .offset = saved.text_at + given.node, .bytes = CLI_FLAGS_TEXT_BYTES - 1ULL});
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
                .cell = cell, .offset = saved.text_at + given.node, .dst = node, .bytes = node_length});
            node[node_length] = '\0';
            if ((node_length == cut) &&
                EMBED_CALL(text_size_one.same, TextSizeOneCfg, .one = node, .other_pointer = args->path, .size = cut))
            {
                CliDefineWord word_text = {0u, 0u};
                (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
                    .cell = cell,
                    .offset = saved.word_at + ((unsigned long long)given.define * EMBED_SIZEOF(word_text)),
                    .dst = &word_text,
                    .bytes = EMBED_SIZEOF(word_text)});
                char name[CLI_FLAGS_TEXT_BYTES];
                char value[CLI_FLAGS_TEXT_BYTES];
                const unsigned long long name_length = g_platform_guard->movable_buf_measure(&(CarcerMovableCfg){
                    .cell = cell, .offset = saved.text_at + word_text.name, .bytes = CLI_FLAGS_TEXT_BYTES - 1ULL});
                (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
                    .cell = cell, .offset = saved.text_at + word_text.name, .dst = name, .bytes = name_length});
                name[name_length] = '\0';
                const unsigned long long value_length = g_platform_guard->movable_buf_measure(&(CarcerMovableCfg){
                    .cell = cell, .offset = saved.text_at + word_text.value, .bytes = CLI_FLAGS_TEXT_BYTES - 1ULL});
                (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
                    .cell = cell, .offset = saved.text_at + word_text.value, .dst = value, .bytes = value_length});
                value[value_length] = '\0';
                EMBED_CALL(cli_flags_define_dispatch, CompileDbFlagsCtx, .name = name, .value = value,
                           .node_text = node, .each = args->each_define_each, .context = args->context);
            }
        }
        done = cut >= length;
        cut += (cut == 0ULL) ? 0ULL : 1ULL;
        cut = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = args->path, .at = cut,
                         .size = length, .set = "/");
    }
    if (cell != EMBED_NULL)
    {
        EMBED_CALL(embed_turnstile_leave, EmbedTurnstileLeaveCfg, &s_saved_turnstiles, place);
    }
}

void cli_compile_db_includes_all(const CliCompileDbRootPathCfg *args)
{
    CliFlagsSaved saved = {.words = 0u};
    unsigned int place = 0u;
    const CarcerMovableEntry *const cell =
        EMBED_CALL(cli_flags_entered, CompileDbFlagsCtx, .root = args->root, .saved_out = &saved, .place_out = &place);
    for (unsigned int at = 0u; (cell != EMBED_NULL) && (at < saved.includes); at += 1u)
    {
        CliIncludeWord include = {0u, 0u};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = cell,
                                .offset = saved.include_at + ((unsigned long long)at * EMBED_SIZEOF(include)),
                                .dst = &include,
                                .bytes = EMBED_SIZEOF(include)});
        char path[CLI_FLAGS_TEXT_BYTES];
        const unsigned long long length = g_platform_guard->movable_buf_measure(&(CarcerMovableCfg){
            .cell = cell, .offset = saved.text_at + include.path, .bytes = CLI_FLAGS_TEXT_BYTES - 1ULL});
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = cell, .offset = saved.text_at + include.path, .dst = path, .bytes = length});
        path[length] = '\0';
        int before = 0;
        unsigned int earlier = 0u;
        while (!before && (earlier < at))
        {
            CliIncludeWord other = {0u, 0u};
            (void)g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = cell,
                                    .offset = saved.include_at + ((unsigned long long)earlier * EMBED_SIZEOF(other)),
                                    .dst = &other,
                                    .bytes = EMBED_SIZEOF(other)});
            before =
                (g_platform_guard->movable_buf_compare(&(CarcerMovableCfg){
                     .cell = cell, .offset = saved.text_at + other.path, .src = path, .bytes = length + 1ULL}) == 0);
            earlier += 1u;
        }
        if (!before)
        {
            EMBED_CALL(args->each, EachPathTypeCfg, .context = args->context, .path = path, .type = include.type);
        }
    }
    if (cell != EMBED_NULL)
    {
        EMBED_CALL(embed_turnstile_leave, EmbedTurnstileLeaveCfg, &s_saved_turnstiles, place);
    }
}

// how many bytes of folders the paths `one` and `other` share, to the last slash both have at the same place
EMBED_INLINE unsigned long long cli_flags_share(const CompileDbFlagsCtx *args)
{
    const char *other = args->other;
    unsigned long long shared = 0ULL;
    // no zero stops the compare, and thus it ends at the zero of the shorter path
    const unsigned long long own = cellul.len(&(CatenaFinitaCfg){.src = args->one, .cap = POOL_BYTES});
    const unsigned long long next = cellul.len(&(CatenaFinitaCfg){.src = other, .cap = POOL_BYTES});
    const unsigned long long reach = ((own < next) ? own : next) + 1ULL;
    shared =
        EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = args->one,
                   .at = cellul.diff(&(CatenaFinitaCfg){.src = args->one, .other = other, .cap = reach}), .set = "/");
    return shared;
}

void cli_compile_db_includes_get(const CliCompileDbRootPathCfg *args)
{
    static const unsigned int s_order[5] = {CLI_INCLUDE_QUOTE, CLI_INCLUDE_FOLDER, CLI_INCLUDE_SYSTEM,
                                            CLI_INCLUDE_AFTER, CLI_INCLUDE_FORCED};
    CliFlagsSaved saved = {.words = 0u};
    unsigned int place = 0u;
    const CarcerMovableEntry *const cell =
        EMBED_CALL(cli_flags_entered, CompileDbFlagsCtx, .root = args->root, .saved_out = &saved, .place_out = &place);
    // the file's own entry, else the entry that shares more of its folders than any other, the first of those that
    // share as many
    unsigned int nearest = JSON_NONE;
    unsigned long long max = 0ULL;
    for (unsigned int at = 0u; (cell != EMBED_NULL) && (at < saved.files); at += 1u)
    {
        CliDefineNode one = {0u, 0u, 0u, 0u, 0u};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = cell,
                                .offset = saved.file_at + ((unsigned long long)at * EMBED_SIZEOF(one)),
                                .dst = &one,
                                .bytes = EMBED_SIZEOF(one)});
        char file[CLI_FLAGS_TEXT_BYTES];
        const unsigned long long file_length = g_platform_guard->movable_buf_measure(&(CarcerMovableCfg){
            .cell = cell, .offset = saved.text_at + one.path, .bytes = CLI_FLAGS_TEXT_BYTES - 1ULL});
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = cell, .offset = saved.text_at + one.path, .dst = file, .bytes = file_length});
        file[file_length] = '\0';
        if (cellul.eq(&(CatenaFinitaCfg){.src = file, .other = args->path, .cap = POOL_BYTES}))
        {
            nearest = at;
            break;
        }
        const unsigned long long shared =
            EMBED_CALL(cli_flags_share, CompileDbFlagsCtx, .one = file, .other = args->path);
        if ((nearest == JSON_NONE) || (shared > max))
        {
            nearest = at;
            max = shared;
        }
    }
    for (unsigned int type = 0u; (nearest != JSON_NONE) && (type < 5u); type += 1u)
    {
        CliDefineNode file = {0u, 0u, 0u, 0u, 0u};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = cell,
                                .offset = saved.file_at + ((unsigned long long)nearest * EMBED_SIZEOF(file)),
                                .dst = &file,
                                .bytes = EMBED_SIZEOF(file)});
        for (unsigned int at = file.include_first; at < (file.include_first + file.includes); at += 1u)
        {
            CliIncludeWord include = {0u, 0u};
            (void)g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = cell,
                                    .offset = saved.include_at + ((unsigned long long)at * EMBED_SIZEOF(include)),
                                    .dst = &include,
                                    .bytes = EMBED_SIZEOF(include)});
            if (include.type == s_order[type])
            {
                char path[CLI_FLAGS_TEXT_BYTES];
                const unsigned long long path_length = g_platform_guard->movable_buf_measure(&(CarcerMovableCfg){
                    .cell = cell, .offset = saved.text_at + include.path, .bytes = CLI_FLAGS_TEXT_BYTES - 1ULL});
                (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
                    .cell = cell, .offset = saved.text_at + include.path, .dst = path, .bytes = path_length});
                path[path_length] = '\0';
                EMBED_CALL(args->each, EachPathTypeCfg, .context = args->context, .path = path, .type = s_order[type]);
            }
        }
    }
    if (cell != EMBED_NULL)
    {
        EMBED_CALL(embed_turnstile_leave, EmbedTurnstileLeaveCfg, &s_saved_turnstiles, place);
    }
}
