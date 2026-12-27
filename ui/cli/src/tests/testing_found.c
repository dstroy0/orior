// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// testing_found.c: a tree's tests found. The call reads a file's tests off the declarations that its grammar plugin's
// walk names. A class's body is the lines after its own that have a deeper indent than it, with blank lines among them.
// A function in a class's body is a method of it where no function of the class contains it. A function outside every
// class is a test where no function contains it.
//
// The tree's Python files are its files with names as the rules name a test file. They are outside the folders that the
// call does not search, and inside the rules' folders where they name any. They go in the order of their paths. Its
// Rust tests follow them
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/text/json_tree/json_tree.h"
#include "../code/symbols_internal.h"
#include "../editor/files.h"
#include "cargo_tests.h"

#include "../../../../includes/text/text.h"

// the folders a search for tests does not go into: environments, what a build writes, and caches
static const char *const s_not_searched[10] = {"venv",        ".venv", "env",  "node_modules", "site-packages",
                                               "__pycache__", "build", "dist", ".tox",         ".nox"};

// no function or class of a test
#define TESTS_NONE 0xffffffffu

// The test frameworks' own names: the base a test case inherits, and the method that builds a class. Then the start
// of the names of a test case's test methods
#define CLI_TESTS_CASE_BASE "TestCase"
#define CLI_TESTS_BUILDER "__init__"
#define CLI_TESTS_CASE_START "test"

// the declarations a file's cell holds first
#define CLI_TESTS_DECLARED 64u

// A declaration a file names. `class_of` is 1 where it declares a class, 0 for a function. Then where its name's
// bytes start in the text and how many, its line, and its body's last line. For a class, 1 where it inherits a test
// case's base
typedef struct
{
    int class_of;
    unsigned long long at;
    unsigned int size;
    unsigned int line;
    unsigned int body_end;
    int test_case;
} TestsDeclared;

// A search's work state, a cell of the temporary tier of the search. It holds the rules and the Rust tests, and a
// file's part. The part
// holds the text and its declarations in a cell that grows as they come, with their count and capacity. `refused` is
// 1 where the cells refused one. Then the leaves the walk saved, its lines' starts and their count. Last, its tests,
// each its function and its class, TESTS_NONE where it has none
typedef struct
{
    const char *text;
    TestsDeclared *declared;
    unsigned int count;
    unsigned int capacity;
    int refused;
    CliLeafRead read;
    unsigned int *line_start;
    unsigned int lines;
    unsigned int *test_function;
    unsigned int *test_class;
    CliTestRules rules;
    CliCargoTests cargo;
} CliTestsWorkState;

typedef struct
{
    const char *text;
    unsigned long long size;
    unsigned int line;
    int *blank;
    unsigned int at;
    unsigned int class_at;
    const CliTestRules *rules;
    int *test_case;
    unsigned int function;
    int bounded;
    unsigned int after;
    const char *file;
    CliTestEach each;
    void *context;
    const char *root;
    CliTestsWorkState *work;
} TestingFoundCtx;
// the lines of `size` bytes of `text`: one more than its newlines, the last line's start after a final newline counted
// as a line's
EMBED_INLINE unsigned int found_lines(const TestingFoundCtx *args)
{
    unsigned int lines = 1u;
    for (const char *at = args->text; at < args->text + args->size; lines += 1u)
    {
        const char *const newline = memor.chr(&(MemoriaCfg){
            .src = at, .val = '\n', .bytes = (embed_word)(args->size - (unsigned long long)(at - args->text))});
        if (newline == EMBED_NULL)
        {
            break;
        }
        at = newline + 1;
    }
    return lines;
}

// the declarations' cell grown to hold one more: 1, or 0 where the cells refuse it
EMBED_INLINE int found_declared_alloc(CliTestsWorkState *work)
{
    const unsigned int capacity = (work->capacity == 0u) ? CLI_TESTS_DECLARED : (work->capacity * 2u);
    TestsDeclared *const grown = g_platform_guard->temporary_buf_alloc(
        (unsigned long long)capacity * EMBED_SIZEOF(TestsDeclared), g_tests_owner);
    if (grown == EMBED_NULL)
    {
        return 0;
    }
    if (work->count != 0u)
    {
        memor.cpy(&(MemoriaCfg){
            .dst = grown, .src = work->declared, .bytes = (embed_word)work->count * EMBED_SIZEOF(TestsDeclared)});
    }
    g_platform_guard->buf_release(work->declared, g_tests_owner);
    work->declared = grown;
    work->capacity = capacity;
    return 1;
}

// a declaration the walk names put on the file's declarations, where it declares a function or a class
static void found_declared(const DeclaredCfg *args)
{
    CliTestsWorkState *const work = (CliTestsWorkState *)args->context;
    const int class_of = cellul.eq(&(CatenaFinitaCfg){.src = args->type, .other = "class", .cap = POOL_BYTES});
    if (!class_of && !cellul.eq(&(CatenaFinitaCfg){.src = args->type, .other = "function", .cap = POOL_BYTES}))
    {
        return;
    }
    if ((work->count == work->capacity) && !found_declared_alloc(work))
    {
        work->refused = 1;
        return;
    }
    // the name is in the copy the walk reads, which holds each line at the text's own bytes
    work->declared[work->count] = (TestsDeclared){class_of,
                                                  (unsigned long long)(args->name - work->read.first),
                                                  (unsigned int)args->length,
                                                  args->line,
                                                  args->line,
                                                  0};
    work->count += 1u;
}

// the indent of the line at `line` of `size` bytes of `text`, and whether the line is blank
EMBED_INLINE unsigned int found_indent(const TestingFoundCtx *args)
{
    const char *text = args->text;
    unsigned long long size = args->size;
    int *blank = args->blank;
    const unsigned long long start = args->work->line_start[args->line];
    // The text gives where the line stops: at its "\n", or at the text's end. Where the text ends in a "\n",
    // found_bodies writes one start fewer than the room holds, and no start follows the last line
    const unsigned long long end =
        EMBED_CALL(platform_text_at.line_at, TextAtCfg, .text = text, .at = start, .size = size).stop;
    unsigned long long at = start;
    at = EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = text, .at = at, .size = end,
                    .set = " \t\r\f\v");
    *blank = (at == end);
    return (unsigned int)(at - start);
}

// each line's start, and each declaration's body's last line, from its own line, the lines of `size` bytes of `text`
EMBED_INLINE void found_bodies(const TestingFoundCtx *args)
{
    const char *text = args->text;
    unsigned long long size = args->size;
    unsigned int lines = 0u;
    for (unsigned long long at = 0ULL; (at < size) && (lines < args->work->lines); lines += 1u)
    {
        args->work->line_start[lines] = (unsigned int)at;
        at = EMBED_CALL(platform_text_at.line_at, TextAtCfg, .text = text, .at = at, .size = size).next;
    }
    for (unsigned int at = 0u; at < args->work->count; at += 1u)
    {
        const unsigned int start = args->work->declared[at].line;
        int blank = 0;
        const unsigned int own = (start < lines)
                                     ? EMBED_CALL(found_indent, TestingFoundCtx, .work = args->work, .text = text,
                                                  .size = size, .line = start, .blank = &blank)
                                     : 0u;
        unsigned int end = start;
        for (unsigned int line = start + 1u; line < lines; line += 1u)
        {
            const unsigned int indent = EMBED_CALL(found_indent, TestingFoundCtx, .work = args->work, .text = text,
                                                   .size = size, .line = line, .blank = &blank);
            if (!blank && (indent <= own))
            {
                break;
            }
            end = line;
        }
        args->work->declared[at].body_end = end;
    }
}

// each class marked where a name on its line after its own ends in a test case's base
EMBED_INLINE void found_bases(const TestingFoundCtx *args)
{
    const unsigned long long base_size = EMBED_SIZEOF(CLI_TESTS_CASE_BASE) - 1u;
    for (unsigned int at = 0u; at < args->work->count; at += 1u)
    {
        TestsDeclared *const class_of = &args->work->declared[at];
        if (!class_of->class_of)
        {
            continue;
        }
        for (unsigned int leaf = 0u; leaf < args->work->read.count; leaf += 1u)
        {
            const CliLeaf *const one = &args->work->read.leaf[leaf];
            const unsigned long long size = one->to - one->from;
            if ((one->line == class_of->line) && (one->from > class_of->at) && ((one->is & CLI_LEAF_NAME) != 0u) &&
                (size >= base_size) &&
                (memor.cmp(&(MemoriaCfg){.src = args->text + one->to - base_size,
                                         .other = CLI_TESTS_CASE_BASE,
                                         .bytes = (embed_word)base_size}) == 0))
            {
                class_of->test_case = 1;
            }
        }
    }
}

// the innermost class whose body contains `line`, TESTS_NONE where none does
EMBED_INLINE unsigned int found_class_get(const TestingFoundCtx *args)
{
    unsigned int found = TESTS_NONE;
    for (unsigned int at = 0u; at < args->work->count; at += 1u)
    {
        const TestsDeclared *const one = &args->work->declared[at];
        if (one->class_of && (one->line < args->line) && (args->line <= one->body_end))
        {
            found = at;
        }
    }
    return found;
}

// whether the declaration at `at` has the name `word`
EMBED_INLINE int found_named(const TestingFoundCtx *args)
{
    const TestsDeclared *const one = &args->work->declared[args->at];
    const embed_word size = cellul.len(&(CatenaFinitaCfg){.src = args->file, .cap = POOL_BYTES});
    return (one->size == size) &&
           (memor.cmp(&(MemoriaCfg){.src = args->text + one->at, .other = args->file, .bytes = size}) == 0);
}

// Whether the class at `class_at` collects its tests. It does where it inherits a test case's base. It does too where
// its name matches the rules' name for a test class and no function of its body builds it. Also whether it inherits
// one
EMBED_INLINE int found_collect(const TestingFoundCtx *args)
{
    const CliTestRules *rules = args->rules;
    int *test_case = args->test_case;
    const TestsDeclared *const class_of = &args->work->declared[args->class_at];
    *test_case = class_of->test_case;
    if (*test_case)
    {
        return 1;
    }
    for (unsigned int at = 0u; at < args->work->count; at += 1u)
    {
        if (!args->work->declared[at].class_of &&
            EMBED_CALL(found_named, TestingFoundCtx, .work = args->work, .text = args->text, .at = at,
                       .file = CLI_TESTS_BUILDER) &&
            (EMBED_CALL(found_class_get, TestingFoundCtx, .work = args->work, .line = args->work->declared[at].line) ==
             args->class_at))
        {
            return 0;
        }
    }
    return EMBED_CALL(cli_testing_rules_rule_size.test_by_name, CliTestingRulesRuleSizeCfg, .rules_read = rules,
                      .rule = &rules->classes, .name = args->text + class_of->at, .size = class_of->size);
}

// whether a function other than the one at `function` contains it, one on a line after `after` where `bounded`
EMBED_INLINE int found_nest(const TestingFoundCtx *args)
{
    const TestsDeclared *const inner = &args->work->declared[args->function];
    for (unsigned int at = 0u; at < args->work->count; at += 1u)
    {
        const TestsDeclared *const outer = &args->work->declared[at];
        if ((at != args->function) && !outer->class_of && (!args->bounded || (outer->line > args->after)) &&
            (outer->line < inner->line) && (inner->body_end <= outer->body_end))
        {
            return 1;
        }
    }
    return 0;
}

// the tests among the declarations, in the order of their lines: their count
EMBED_INLINE unsigned int found_tests(const TestingFoundCtx *args)
{
    const CliTestRules *rules = args->rules;
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < args->work->count; at += 1u)
    {
        const TestsDeclared *const function = &args->work->declared[at];
        if (function->class_of)
        {
            continue;
        }
        const unsigned int class_at =
            EMBED_CALL(found_class_get, TestingFoundCtx, .work = args->work, .line = function->line);
        const char *const name = args->text + function->at;
        const unsigned int size = function->size;
        int is_test = 0;
        if (class_at != TESTS_NONE)
        {
            int test_case = 0;
            const int collected = EMBED_CALL(found_collect, TestingFoundCtx, .work = args->work, .text = args->text,
                                             .class_at = class_at, .rules = rules, .test_case = &test_case);
            const int method = !EMBED_CALL(found_nest, TestingFoundCtx, .work = args->work, .function = at,
                                           .bounded = 1, .after = args->work->declared[class_at].line);
            const int test_name =
                test_case ? ((size >= EMBED_SIZEOF(CLI_TESTS_CASE_START) - 1u) &&
                             (memor.cmp(&(MemoriaCfg){.src = name,
                                                      .other = CLI_TESTS_CASE_START,
                                                      .bytes = EMBED_SIZEOF(CLI_TESTS_CASE_START) - 1u}) == 0))
                          : EMBED_CALL(cli_testing_rules_rule_size.test_by_name, CliTestingRulesRuleSizeCfg,
                                       .rules_read = rules, .rule = &rules->functions, .name = name, .size = size);
            is_test = collected && method && test_name;
        }
        else
        {
            is_test = !EMBED_CALL(found_nest, TestingFoundCtx, .work = args->work, .function = at, .bounded = 0,
                                  .after = 0u) &&
                      EMBED_CALL(cli_testing_rules_rule_size.test_by_name, CliTestingRulesRuleSizeCfg,
                                 .rules_read = rules, .rule = &rules->functions, .name = name, .size = size);
        }
        if (is_test)
        {
            args->work->test_function[count] = at;
            args->work->test_class[count] = class_at;
            count += 1u;
        }
    }
    return count;
}

// The file's leaves and declarations read off the walk, and its lines' starts and tests given cells. Returns 1, or 0
// where the walk does not read the file or the cells refuse it
EMBED_INLINE int found_read(const TestingFoundCtx *args)
{
    CliTestsWorkState *const work = args->work;
    work->text = args->text;
    work->declared = EMBED_NULL;
    work->count = 0u;
    work->capacity = 0u;
    work->refused = 0;
    work->line_start = EMBED_NULL;
    const int leaved = EMBED_CALL(cli_symbols_path_internal.leaves_declare, CliSymbolsPathCtx, .path = args->file,
                                  .state = "root", .text = args->text, .size = args->size, .read = &work->read,
                                  .each = found_declared, .context = work);
    if (!leaved || work->refused)
    {
        return 0;
    }
    work->lines = EMBED_CALL(found_lines, TestingFoundCtx, .work = args->work, .text = args->text, .size = args->size);
    const unsigned long long bytes =
        ((unsigned long long)work->lines + (2ULL * work->count)) * EMBED_SIZEOF(unsigned int);
    work->line_start = g_platform_guard->temporary_buf_alloc(bytes, g_tests_owner);
    if (work->line_start == EMBED_NULL)
    {
        return 0;
    }
    work->test_function = work->line_start + work->lines;
    work->test_class = work->test_function + work->count;
    return 1;
}

// the file's cells given back
EMBED_INLINE void found_release(CliTestsWorkState *work)
{
    g_platform_guard->buf_release(work->read.leaf, g_leaves_owner);
    work->read.leaf = EMBED_NULL;
    work->read.count = 0u;
    work->read.capacity = 0u;
    g_platform_guard->buf_release(work->declared, g_tests_owner);
    work->declared = EMBED_NULL;
    work->count = 0u;
    work->capacity = 0u;
    g_platform_guard->buf_release(work->line_start, g_tests_owner);
    work->line_start = EMBED_NULL;
}

// the tests of `file`, its `size` bytes of `text`, each passed to `each`, in cells taken for the file and given back
// after
static void found_in(const TestingFoundCtx *args)
{
    const char *text = args->text;
    unsigned long long size = args->size;
    const int read =
        EMBED_CALL(found_read, TestingFoundCtx, .work = args->work, .file = args->file, .text = text, .size = size);
    if (read)
    {
        EMBED_CALL(found_bodies, TestingFoundCtx, .work = args->work, .text = text, .size = size);
        EMBED_CALL(found_bases, TestingFoundCtx, .work = args->work, .text = text);
        const unsigned int count =
            EMBED_CALL(found_tests, TestingFoundCtx, .work = args->work, .text = text, .rules = args->rules);
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            const TestsDeclared *const function = &args->work->declared[args->work->test_function[at]];
            const unsigned int class_at = args->work->test_class[at];
            const TestsDeclared *const class_of =
                (class_at != TESTS_NONE) ? &args->work->declared[class_at] : EMBED_NULL;
            char id[PATH_MAX_LEN * 2u];
            char class_name[NAME_MAX_LEN];
            char name[NAME_MAX_LEN];
            VerbaLinea line = {id, EMBED_SIZEOF(id), 0ULL};
            VerbaLinea class_line = {class_name, EMBED_SIZEOF(class_name), 0ULL};
            VerbaLinea name_line = {name, EMBED_SIZEOF(name), 0ULL};
            mmgr_line_put(&line, args->file);
            mmgr_line_put(&line, "::");
            if (class_of != EMBED_NULL)
            {
                mmgr_line_put_n(&line, text + class_of->at, class_of->size);
                mmgr_line_put(&line, "::");
                mmgr_line_put_n(&class_line, text + class_of->at, class_of->size);
            }
            mmgr_line_put_n(&line, text + function->at, function->size);
            mmgr_line_put_n(&name_line, text + function->at, function->size);
            if (!mmgr_line_finish(&line) || !mmgr_line_finish(&name_line) ||
                ((class_of != EMBED_NULL) && !mmgr_line_finish(&class_line)))
            {
                continue;
            }
            CliTest test = {id, args->file, (class_of != EMBED_NULL) ? class_name : EMBED_NULL, name, function->line};
            EMBED_CALL(args->each, CliTestEachCfg, .context = args->context, .test = &test);
        }
    }
    found_release(args->work);
}

// Whether the path `file` is one the rules search for tests. It is a Python file with the name of a test file,
// outside the folders the search passes over. It lies inside the rules' folders where they name any
EMBED_INLINE int found_search(const TestingFoundCtx *args)
{
    const CliTestRules *rules = args->rules;
    const embed_word length = cellul.len(&(CatenaFinitaCfg){.src = args->file, .cap = POOL_BYTES});
    if ((length < 3u) ||
        (!cellul.eq(&(CatenaFinitaCfg){.src = args->file + length - 3u, .other = ".py", .cap = POOL_BYTES})))
    {
        return 0;
    }
    for (const char *part = args->file; *part != '\0';)
    {
        const char *const slash = cellul.chr(&(CatenaFinitaCfg){.src = part, .cap = POOL_BYTES, .byte = '/'});
        const embed_word size = (slash != EMBED_NULL) ? (embed_word)(slash - part)
                                                      : cellul.len(&(CatenaFinitaCfg){.src = part, .cap = POOL_BYTES});
        for (unsigned int at = 0u; at < 10u; at += 1u)
        {
            if ((cellul.len(&(CatenaFinitaCfg){.src = s_not_searched[at], .cap = POOL_BYTES}) == size) &&
                (memor.cmp(&(MemoriaCfg){.src = part, .other = s_not_searched[at], .bytes = size}) == 0))
            {
                return 0;
            }
        }
        part += size + ((slash != EMBED_NULL) ? 1u : 0u);
    }
    const char *const slash =
        EMBED_CALL(text_byte.last, TextByteCfg, .text = args->file,
                   .length_value = cellul.len(&(CatenaFinitaCfg){.src = args->file, .cap = POOL_BYTES}), .byte = '/');
    const char *const base = (slash != EMBED_NULL) ? slash + 1 : args->file;
    if (!EMBED_CALL(cli_testing_rules_rule_size.test_by_name, CliTestingRulesRuleSizeCfg, .rules_read = rules,
                    .rule = &rules->files, .name = base,
                    .size = cellul.len(&(CatenaFinitaCfg){.src = base, .cap = POOL_BYTES})))
    {
        return 0;
    }
    int inside = (rules->paths.count == 0u);
    for (unsigned int at = 0u; !inside && (at < rules->paths.count); at += 1u)
    {
        const char *const place = EMBED_CALL(cli_testing_rules_rule.test_rule_value, CliTestingRulesRuleCfg,
                                             .rules_read = rules, .rule = &rules->paths, .at = at);
        embed_word position_size = cellul.len(&(CatenaFinitaCfg){.src = place, .cap = POOL_BYTES});
        inside = (cellul.eq(&(CatenaFinitaCfg){.src = args->file, .other = place, .cap = POOL_BYTES}));
        position_size = (embed_word)EMBED_CALL(text_at_size_classes.back_end, TextAtSizeClassesCfg, .text = place,
                                               .at = position_size, .set = "/");
        inside =
            inside || ((length > position_size) &&
                       (memor.cmp(&(MemoriaCfg){.src = args->file, .other = place, .bytes = position_size}) == 0) &&
                       (args->file[position_size] == '/'));
    }
    return inside;
}

// each of the tree's Python files the rules search read and its tests passed on, with the find's args the context
static void python_files_found(const FilesEachCfg *view)
{
    const TestingFoundCtx *const args = view->context;
    const char *root = args->root;
    const Picked *const files = view->files;
    for (unsigned int index = 0u; index < files->count; index += 1u)
    {
        char file_read[PATH_MAX_LEN];
        const char *const file =
            EMBED_CALL(cli_files_view_read.at, FilesViewCfg, .view = files, .index = index, .path_out = file_read);
        if (!EMBED_CALL(found_search, TestingFoundCtx, .work = args->work, .file = file, .rules = &args->work->rules))
        {
            continue;
        }
        char path[PATH_MAX_LEN];
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = root, .relative = file, .joined = path);
        unsigned long long size = 0ULL;
        if (!EMBED_CALL(path_size_internal.file_size, PathSizeCtx, .path = path, .size_pointer = &size))
        {
            continue;
        }
        unsigned char *const bytes = g_platform_guard->temporary_buf_alloc(size + 1ULL, g_tests_owner);
        if (bytes == EMBED_NULL)
        {
            continue;
        }
        const unsigned long long read = qry_member_file_read(path, bytes, size + 1ULL);
        const char *const text = (const char *)bytes;
        if ((read != QRY_MEMBER_UNREAD) &&
            EMBED_CALL(json_tree_size.utf8_valid, JsonTreeSizeCfg, .bytes = text, .size = read))
        {
            EMBED_CALL(found_in, TestingFoundCtx, .work = args->work, .file = file, .text = text, .size = read,
                       .rules = &args->work->rules, .each = args->each, .context = args->context);
        }
        g_platform_guard->buf_release(bytes, g_tests_owner);
    }
}

// the Python tests of the tree at `root`, in the work state of the search
EMBED_INLINE void found_python(const TestingFoundCtx *args)
{
    const char *root = args->root;
    EMBED_CALL(cli_testing_rules.test_rules_get, CliTestingRulesCfg, .root = root, .rules = &args->work->rules);
    TestingFoundCtx found = *args;
    (void)EMBED_CALL(cli_files_root_paths.each, FilesRootPathsCfg, .root = root, .each = python_files_found,
                     .context = &found);
}

// the work state of one search taken, a cell of the temporary tier with every part empty. The result is the work
// state, or EMBED_NULL where the cells cannot meet it
static CliTestsWorkState *found_work_taken(void)
{
    CliTestsWorkState *const work = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*work), g_tests_owner);
    if (work != EMBED_NULL)
    {
        memor.set(&(MemoriaCfg){.dst = work, .val = 0, .bytes = EMBED_SIZEOF(*work)});
    }
    return work;
}

void cli_tests_in(const CliTestingRulesTextCfg *args)
{
    CliTestsWorkState *const work = found_work_taken();
    if (work != EMBED_NULL)
    {
        EMBED_CALL(found_in, TestingFoundCtx, .work = work, .file = args->file, .text = args->text, .size = args->size,
                   .rules = args->rules_read, .each = args->each, .context = args->context);
        g_platform_guard->buf_release(work, g_tests_owner);
    }
}

void cli_tests_python_find(const CliTestingRootCfg *args)
{
    CliTestsWorkState *const work = found_work_taken();
    if (work != EMBED_NULL)
    {
        EMBED_CALL(found_python, TestingFoundCtx, .work = work, .root = args->root, .each = args->each,
                   .context = args->context);
        g_platform_guard->buf_release(work, g_tests_owner);
    }
}

void cli_tests_find(const CliTestingRootCfg *args)
{
    const char *root = args->root;
    CliTestsWorkState *const work = found_work_taken();
    if (work == EMBED_NULL)
    {
        return;
    }
    EMBED_CALL(found_python, TestingFoundCtx, .work = work, .root = root, .each = args->each, .context = args->context);
    EMBED_CALL(cli_cargo_tests_table.cargo_find, CliCargoTestsCfg, .root = root, .tests = &work->cargo);
    for (unsigned int at = 0u; at < work->cargo.count; at += 1u)
    {
        EMBED_CALL(args->each, CliTestEachCfg, .context = args->context, .test = &work->cargo.found[at].test);
    }
    CliCargoPiece *piece = work->cargo.pieces;
    while (piece != EMBED_NULL)
    {
        CliCargoPiece *const next = piece->next;
        g_platform_guard->buf_release(piece, g_cargo_owner);
        piece = next;
    }
    g_platform_guard->buf_release(work->cargo.found, g_cargo_owner);
    work->cargo = (CliCargoTests){EMBED_NULL, 0u, 0u, EMBED_NULL, 0ULL, 0};
    g_platform_guard->buf_release(work, g_tests_owner);
}
