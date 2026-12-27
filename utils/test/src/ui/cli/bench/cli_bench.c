// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// cli_bench.c: the time of the common paths of the command line over a corpus, the C sources of the tree. A pass reads
// each file, reads it as UTF-8, counts its UTF-16 units, or decodes its characters. Other passes search it for a
// needle, sift it, read its declarations, and color its lines with the C grammar. Then come a sort of the paths, the
// JSON of the tree, and a search of the tree.
//
// Each pass goes `repeat` times, and its row has the least time: `name<tab>bytes<tab>microseconds<tab>megabytes a
// second`. The row of the corpus and the repeats comes first. The first argument is a file of paths, one on each line,
// and the second one is the top of the tree
#include "../../../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../../../includes/base/error_frame/error_note.h"
#include "../../../../../../includes/develop/code/symbols.h"
#include "../../../../../../includes/text/json_tree/json_tree.h"
#include "../../../../../../includes/text/regexp/regexp.h"
#include "../../../../../../includes/text/sift.h"
#include "../../../../../../includes/text/text.h"
#include "../../../../../../ui/cli/src/editor/files.h"
#include "../../../../../../ui/cli/src/editor/highlight.h"
#include "bench.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_types.h"

#define BENCH_FILES 4096u
#define BENCH_NEEDLE "buf_release"

static char (*s_paths)[PATH_MAX_LEN];
static unsigned int s_count;
static unsigned int s_repeat = 5u;
static char s_root[PATH_MAX_LEN];

static BenchFile *s_corpus;

// what a pass over the corpus does with one loaded file, its bytes counted into the pass's sum
typedef void (*BenchEach)(const BenchEachCfg *args);

void bench_row(const char *name, BenchMeasure measure)
{
    const double seconds = (double)measure.min / 1000000.0;
    const double rate = (seconds > 0.0) ? ((double)measure.bytes / (1024.0 * 1024.0)) / seconds : 0.0;
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, name);
        mmgr_line_put(output_line, "\t");
        mmgr_line_decimal(output_line, measure.bytes, 1u);
        mmgr_line_put(output_line, "\t");
        mmgr_line_decimal(output_line, measure.min, 1u);
        mmgr_line_put(output_line, "\t");
        mmgr_line_fixed(output_line, (double)(rate), 1u, 0u, EMBED_FALSE);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    platform_line_flushed();
}

// `each` run over every loaded file `s_repeat` times: the bytes and the least time
static BenchMeasure bench_pass(BenchEach each, void *context)
{
    BenchMeasure measure = {0ULL, ~0ULL};
    for (unsigned int round = 0u; round < s_repeat; round += 1u)
    {
        unsigned long long bytes = 0ULL;
        const unsigned long long began = clock_microseconds();
        for (unsigned int at = 0u; at < s_count; at += 1u)
        {
            if (s_corpus[at].bytes != EMBED_NULL)
            {
                EMBED_CALL(each, BenchEachCfg, .path = s_paths[at], .bytes = s_corpus[at].bytes,
                           .size = s_corpus[at].size, .context = context);
                bytes += s_corpus[at].size;
            }
        }
        const unsigned long long consumed = clock_microseconds() - began;
        measure.bytes = bytes;
        measure.min = (consumed < measure.min) ? consumed : measure.min;
    }
    return measure;
}

static void each_read(const BenchEachCfg *args)
{
    const char *path = args->path;
    const unsigned char *bytes = args->bytes;
    unsigned long long size = args->size;
    (void)bytes;
    (void)size;
    unsigned long long read = 0ULL;
    const unsigned char *const again = EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = path,
                                                  .size_pointer = &read, .owner = g_checks_owner);
    g_platform_guard->buf_release((void *)(embed_word)again, (g_checks_owner));
}

static void each_utf8(const BenchEachCfg *args)
{
    const char *path = args->path;
    const unsigned char *bytes = args->bytes;
    unsigned long long size = args->size;
    (void)bytes;
    (void)size;
    unsigned long long read = 0ULL;
    const unsigned char *const again = EMBED_CALL(path_internal.file_alloc_utf8, CommandLinePathCtx, .path = path,
                                                  .size_pointer = &read, .owner = g_checks_owner);
    g_platform_guard->buf_release((void *)(embed_word)again, (g_checks_owner));
}

static void each_units(const BenchEachCfg *args)
{
    unsigned long long size = args->size;
    void *context = args->context;
    *(unsigned long long *)context +=
        EMBED_CALL(text_size_byte.units, TextSizeByteCfg, .text = (const char *)args->bytes, .size = size);
}

static void each_characters(const BenchEachCfg *args)
{
    unsigned long long size = args->size;
    unsigned int *const characters = args->context;
    (void)EMBED_CALL(regexp_text.characters, RegexpTextCfg, .text = (const char *)args->bytes, .size = size,
                     .characters = characters, .capacity_u64 = size);
}

// the file read as UTF-8 a byte that starts no character at a time read as U+FFFD, into the line `context` from its
// start
static void each_lossy(const BenchEachCfg *args)
{
    VerbaLinea *const line = args->context;
    line->at = 0ULL;
    EMBED_CALL(json_tree_length_out.lossy, JsonTreeLengthOutCfg, .out = line, .text_bytes = args->bytes,
               .length = args->size);
}

static void each_find(const BenchEachCfg *args)
{
    unsigned long long size = args->size;
    void *context = args->context;
    unsigned long long at = 0ULL;
    *(unsigned long long *)context += (unsigned long long)EMBED_CALL(
        text_size_at.find, TextSizeAtCfg, .text = (const char *)args->bytes, .length_value = size,
        .required = BENCH_NEEDLE, .size = EMBED_SIZEOF(BENCH_NEEDLE) - 1u, .at_pointer = &at);
}

static void sift_found(const EachAtCfg *args)
{
    void *context = args->context;
    *(unsigned long long *)context += 1ULL;
}

static void each_sift(const BenchEachCfg *args)
{
    void *context = args->context;
    (void)EMBED_CALL(sift_length_table.find_all, SiftLengthCfg, .text = args->bytes, .length = args->size,
                     .needle = (const unsigned char *)BENCH_NEEDLE, .needle_length = EMBED_SIZEOF(BENCH_NEEDLE) - 1u,
                     .fold = 0, .found = sift_found, .context = context);
}

// the corpus joined into one text of `whole` bytes and sifted for the needle `s_repeat` times, the least time recorded:
// the row "sift whole"
static void bench_sift_file(unsigned long long whole)
{
    // the corpus gives the size, which can pass the room of a region: the persistent tier
    unsigned char *const text = g_platform_guard->persistent_buf_alloc(whole + 1ULL, g_checks_owner);
    if (text == EMBED_NULL)
    {
        return;
    }
    unsigned long long used = 0ULL;
    for (unsigned int at = 0u; at < s_count; at += 1u)
    {
        if (s_corpus[at].bytes != EMBED_NULL)
        {
            memor.cpy(&(MemoriaCfg){.dst = text + used, .src = s_corpus[at].bytes, .bytes = s_corpus[at].size});
            used += s_corpus[at].size;
        }
    }
    BenchMeasure counted = {used, ~0ULL};
    for (unsigned int round = 0u; round < s_repeat; round += 1u)
    {
        unsigned long long sum = 0ULL;
        const unsigned long long began = clock_microseconds();
        (void)EMBED_CALL(sift_length_table.find_all, SiftLengthCfg, .text = text, .length = used,
                         .needle = (const unsigned char *)BENCH_NEEDLE,
                         .needle_length = EMBED_SIZEOF(BENCH_NEEDLE) - 1u, .fold = 0, .found = sift_found,
                         .context = &sum);
        const unsigned long long consumed = clock_microseconds() - began;
        counted.min = (consumed < counted.min) ? consumed : counted.min;
    }
    g_platform_guard->buf_release(text, g_checks_owner);
    bench_row("sift whole", counted);
}

static void declared(const DeclaredCfg *args)
{
    void *context = args->context;
    *(unsigned long long *)context += 1ULL;
}

static void each_symbols(const BenchEachCfg *args)
{
    const char *path = args->path;
    unsigned long long size = args->size;
    void *context = args->context;
    EMBED_CALL(symbols_path_text_size.declare, SymbolsPathTextSizeCfg, .path = path, .text = (const char *)args->bytes,
               .size = size, .each_declared = declared, .context = context);
}

// A file's lines for the colorer: a copy of its text with each newline made a terminator, and a pointer to each line
typedef struct
{
    const char *key;
    char *copy;
    const char **lines;
    VerbaLinea out;
    unsigned long long colored;
} BenchColoring;

// The lines of the `size` bytes of `text`. Where `lines` is not EMBED_NULL, each line goes into it, and a zero ends the
// line. The answer is the count of the lines
static unsigned int lines_parted(char *text, unsigned long long size, const char **lines)
{
    unsigned int count = 0u;
    char *line = text;
    while (line != EMBED_NULL)
    {
        const unsigned long long left = size - (unsigned long long)(line - text);
        char *const end = (char *)memor.chr(&(MemoriaCfg){.src = line, .bytes = left, .val = '\n'});
        if (lines != EMBED_NULL)
        {
            lines[count] = line;
        }
        if ((lines != EMBED_NULL) && (end != EMBED_NULL))
        {
            *end = '\0';
        }
        count += 1u;
        line = (end != EMBED_NULL) ? (end + 1) : EMBED_NULL;
    }
    return count;
}

static void each_color(const BenchEachCfg *args)
{
    const unsigned char *bytes = args->bytes;
    BenchColoring *const coloring = args->context;
    memor.cpy(&(MemoriaCfg){.dst = coloring->copy, .src = bytes, .bytes = args->size});
    coloring->copy[args->size] = '\0';
    const unsigned int count = lines_parted(coloring->copy, args->size, coloring->lines);
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    coloring->out.at = 0ULL;
    coloring->colored += (unsigned long long)EMBED_CALL(cli_highlight_key_err_msg.color, CliHighlightKeyErrMsgCfg,
                                                        .key = coloring->key, .state = "", .lines = coloring->lines,
                                                        .count = count, .out = &coloring->out, .err_msg = &err_msg);
}

BenchMeasure bench_colored(const char *key, const BenchFile *files, unsigned int count, unsigned int repeat,
                           unsigned long long largest)
{
    (void)repeat;
    // the cell of the lines takes the count of the file with the most lines
    unsigned int most = 1u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        // the count changes no byte of the text
        char *const text = (char *)(embed_word)files[at].bytes;
        const unsigned int lines = (text != EMBED_NULL) ? lines_parted(text, files[at].size, EMBED_NULL) : 0u;
        most = (lines > most) ? lines : most;
    }
    // the corpus gives the size, which can pass the room of a region: the persistent tier
    BenchColoring coloring = {
        key,
        g_platform_guard->persistent_buf_alloc(largest + 1ULL, g_checks_owner),
        g_platform_guard->persistent_buf_alloc((unsigned long long)most * EMBED_SIZEOF(const char *), g_checks_owner),
        {EMBED_NULL, 0ULL, 0ULL},
        0ULL};
    char *const out_cell = g_platform_guard->temporary_buf_alloc(1ULL << 22u, g_checks_owner);
    coloring.out = mmgr_line_over(out_cell, 1ULL << 22u);
    const BenchMeasure measure = bench_pass(each_color, &coloring);
    g_platform_guard->buf_release(coloring.out.out, g_checks_owner);
    g_platform_guard->buf_release(coloring.copy, g_checks_owner);
    g_platform_guard->buf_release(coloring.lines, g_checks_owner);
    return measure;
}

// the corpus read: each line of `list` a path, loaded whole
static int bench_corpus(const char *list)
{
    unsigned long long size = 0ULL;
    const unsigned char *const text = EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = list,
                                                 .size_pointer = &size, .owner = g_checks_owner);
    if (text == EMBED_NULL)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "the corpus list ");
            mmgr_line_put(&engine_note.line, list);
            mmgr_line_put(&engine_note.line, " was not read");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 0;
    }
    s_paths = g_platform_guard->persistent_buf_alloc((unsigned long long)BENCH_FILES * PATH_MAX_LEN, g_checks_owner);
    s_corpus = g_platform_guard->persistent_buf_alloc((unsigned long long)BENCH_FILES * EMBED_SIZEOF(BenchFile),
                                                      g_checks_owner);
    unsigned long long start = 0ULL;
    for (unsigned long long at = 0ULL; (at <= size) && (s_count < BENCH_FILES); at += 1ULL)
    {
        if ((at < size) && (text[at] != '\n'))
        {
            continue;
        }
        unsigned long long end = at;
        end -= ((end > start) && (text[end - 1ULL] == '\r')) ? 1ULL : 0ULL;
        if ((end > start) && (end - start < PATH_MAX_LEN))
        {
            memor.cpy(&(MemoriaCfg){.dst = s_paths[s_count], .src = text + start, .bytes = end - start});
            s_paths[s_count][end - start] = '\0';
            s_corpus[s_count].bytes =
                EMBED_CALL(path_internal.file_alloc_utf8, CommandLinePathCtx, .path = s_paths[s_count],
                           .size_pointer = &s_corpus[s_count].size, .owner = g_checks_owner);
            s_count += 1u;
        }
        start = at + 1ULL;
    }
    g_platform_guard->buf_release((void *)(embed_word)text, (g_checks_owner));
    return s_count > 0u;
}

// the C grammar of the tree's plugin cached under bench-c: 1, or 0
static int bench_grammar_cached(void)
{
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "ui/plugins/c/plugin.json",
               .joined = path);
    unsigned long long size = 0ULL;
    const unsigned char *const text = EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = path,
                                                 .size_pointer = &size, .owner = g_checks_owner);
    if (text == EMBED_NULL)
    {
        return 0;
    }
    Json json;
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const unsigned int root = EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg,
                                         .json = &json, .text = (const char *)text, .size = size, .nodes_more = 0u,
                                         .text_more = 0ULL, .err_msg = &err_msg, .owner = g_checks_owner);
    const int cached = (root != JSON_NONE) &&
                       EMBED_CALL(cli_highlight_key_json.store, CliHighlightKeyJsonCfg, .key = "bench-c", .json = &json,
                                  .def = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &json,
                                                    .object = root, .name = "grammar"),
                                  .err_msg = &err_msg);
    g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&json),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    g_platform_guard->buf_release((void *)(embed_word)text, (g_checks_owner));
    return cached;
}

// the JSON files of the tree that the passes over JSON read: the C plugin and the toolchains
static const char *const s_json_files[2] = {"ui/plugins/c/plugin.json", "includes/develop/toolchains/toolchains.json"};

// The tokens of the JSON files counted, as a read of a tree counts them for its cell. Each file goes 200 times in a
// repeat, and the sum of the counts goes into `sum`. The answer is the measure
static BenchMeasure bench_json_tokens(unsigned long long *sum)
{
    BenchMeasure measure = {0ULL, ~0ULL};
    for (unsigned int round = 0u; round < s_repeat; round += 1u)
    {
        unsigned long long bytes = 0ULL;
        unsigned long long consumed = 0ULL;
        for (unsigned int at = 0u; at < 2u; at += 1u)
        {
            char path[PATH_MAX_LEN];
            EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = s_json_files[at],
                       .joined = path);
            unsigned long long size = 0ULL;
            const unsigned char *const text = EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = path,
                                                         .size_pointer = &size, .owner = g_checks_owner);
            if (text == EMBED_NULL)
            {
                continue;
            }
            const unsigned long long began = clock_microseconds();
            for (unsigned int times = 0u; times < 200u; times += 1u)
            {
                *sum += EMBED_CALL(json_tree_text.json_tokens_count, JsonTreeTextCfg, .text = (const char *)text,
                                   .size = size);
            }
            consumed += clock_microseconds() - began;
            bytes += 200ULL * size;
            g_platform_guard->buf_release((void *)(embed_word)text, (g_checks_owner));
        }
        measure.bytes = bytes;
        measure.min = (consumed < measure.min) ? consumed : measure.min;
    }
    return measure;
}

static BenchMeasure bench_json(BenchMeasure *write)
{
    BenchMeasure measure = {0ULL, ~0ULL};
    *write = measure;
    for (unsigned int round = 0u; round < s_repeat; round += 1u)
    {
        unsigned long long bytes = 0ULL;
        unsigned long long consumed = 0ULL;
        unsigned long long consumed_write = 0ULL;
        for (unsigned int at = 0u; at < 2u; at += 1u)
        {
            char path[PATH_MAX_LEN];
            EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = s_json_files[at],
                       .joined = path);
            unsigned long long size = 0ULL;
            const unsigned char *const text = EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = path,
                                                         .size_pointer = &size, .owner = g_checks_owner);
            if (text == EMBED_NULL)
            {
                continue;
            }
            const unsigned long long out_capacity = size + 1024ULL;
            char *const out_cell = g_platform_guard->temporary_buf_alloc(out_capacity, g_checks_owner);
            VerbaLinea out = mmgr_line_over(out_cell, out_capacity);
            char why[ERR_MSG_MAX_LEN];
            VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
            for (unsigned int times = 0u; times < 20u; times += 1u)
            {
                Json json;
                const unsigned long long began = clock_microseconds();
                const unsigned int root =
                    EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg, .json = &json,
                               .text = (const char *)text, .size = size, .nodes_more = 0u, .text_more = 0ULL,
                               .err_msg = &err_msg, .owner = g_checks_owner);
                const unsigned long long read = clock_microseconds();
                out.at = 0ULL;
                EMBED_CALL(json_tree_node_out.json_write, JsonTreeNodeOutCfg, .json_read = &json, .node = root,
                           .out = &out, .indent = 0u, .sorted = 0);
                consumed_write += clock_microseconds() - read;
                consumed += read - began;
                g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
                EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&json),
                           .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL,
                           .text_max = 0ULL);
                bytes += size;
            }
            g_platform_guard->buf_release(out.out, g_checks_owner);
            g_platform_guard->buf_release((void *)(embed_word)text, (g_checks_owner));
        }
        measure.bytes = bytes;
        measure.min = (consumed < measure.min) ? consumed : measure.min;
        write->bytes = bytes;
        write->min = (consumed_write < write->min) ? consumed_write : write->min;
    }
    return measure;
}

// the corpus's paths sorted, a copy each time
static BenchMeasure bench_sorted(void)
{
    BenchMeasure measure = {0ULL, ~0ULL};
    // the corpus gives the size, which can pass the room of a region: the persistent tier
    char (*const copy)[PATH_MAX_LEN] =
        g_platform_guard->persistent_buf_alloc((unsigned long long)s_count * PATH_MAX_LEN, g_checks_owner);
    for (unsigned int round = 0u; round < s_repeat; round += 1u)
    {
        memor.cpy(&(MemoriaCfg){.dst = copy, .src = s_paths, .bytes = (unsigned long long)s_count * PATH_MAX_LEN});
        const unsigned long long began = clock_microseconds();
        EMBED_CALL(text_paths.paths_sort, TextPathsCfg, .paths = copy, .count = s_count);
        const unsigned long long consumed = clock_microseconds() - began;
        measure.bytes = (unsigned long long)s_count * PATH_MAX_LEN;
        measure.min = (consumed < measure.min) ? consumed : measure.min;
    }
    g_platform_guard->buf_release(copy, g_checks_owner);
    return measure;
}

// The cost of one take and one give of a cell of 4 KiB with the cells of the corpus alive. A round has
// `BENCH_CELL_TURNS` of them
#define BENCH_CELL_TURNS 2000u
static BenchMeasure bench_cells(void)
{
    BenchMeasure measure = {0ULL, ~0ULL};
    for (unsigned int round = 0u; round < s_repeat; round += 1u)
    {
        const unsigned long long began = clock_microseconds();
        for (unsigned int turn = 0u; turn < BENCH_CELL_TURNS; turn += 1u)
        {
            void *const cell = g_platform_guard->persistent_buf_alloc(4096ULL, g_checks_owner);
            g_platform_guard->buf_release(cell, g_checks_owner);
        }
        const unsigned long long consumed = clock_microseconds() - began;
        measure.bytes = (unsigned long long)BENCH_CELL_TURNS * 4096ULL;
        measure.min = (consumed < measure.min) ? consumed : measure.min;
    }
    return measure;
}

int main(int argc, char **argv)
{
    (void)pool_made(POOL_BYTES);
    if (argc < 3)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "cli_bench <corpus list> <tree> [repeat]");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 2;
    }
    s_repeat = (argc > 3) ? (unsigned int)(unsigned long)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = argv[3],
                                                                    .end = EMBED_NULL, .base = 10)
                          : s_repeat;
    s_repeat = (s_repeat == 0u) ? 1u : s_repeat;
    memor.cpy(&(MemoriaCfg){.dst = s_root,
                            .src = argv[2],
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = argv[2], .cap = POOL_BYTES}) + 1u});
    if (!bench_corpus(argv[1]))
    {
        return 1;
    }
    unsigned long long whole = 0ULL;
    unsigned long long largest = 0ULL;
    for (unsigned int at = 0u; at < s_count; at += 1u)
    {
        whole += s_corpus[at].size;
        largest = (s_corpus[at].size > largest) ? s_corpus[at].size : largest;
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "corpus\t");
        mmgr_line_decimal(output_line, whole, 1u);
        mmgr_line_put(output_line, "\t");
        mmgr_line_decimal(output_line, s_count, 1u);
        mmgr_line_put(output_line, "\t");
        mmgr_line_decimal(output_line, s_repeat, 1u);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    bench_row("cell-read", bench_pass(each_read, EMBED_NULL));
    bench_row("utf8", bench_pass(each_utf8, EMBED_NULL));
    unsigned long long sum = 0ULL;
    bench_row("units", bench_pass(each_units, &sum));
    // the corpus gives the size, which can pass the room of a region: the persistent tier
    unsigned int *const characters =
        g_platform_guard->persistent_buf_alloc((largest + 1ULL) * EMBED_SIZEOF(unsigned int), g_checks_owner);
    bench_row("characters", bench_pass(each_characters, characters));
    g_platform_guard->buf_release(characters, g_checks_owner);
    // each byte that starts no character written as U+FFFD's three bytes at max
    char *const lossy_cell = g_platform_guard->persistent_buf_alloc((3ULL * largest) + 1ULL, g_checks_owner);
    VerbaLinea lossy = {lossy_cell, (3ULL * largest) + 1ULL, 0ULL};
    bench_row("lossy", bench_pass(each_lossy, &lossy));
    g_platform_guard->buf_release(lossy_cell, g_checks_owner);
    sum = 0ULL;
    bench_row("find", bench_pass(each_find, &sum));
    sum = 0ULL;
    bench_row("sift", bench_pass(each_sift, &sum));
    bench_sift_file(whole);
    sum = 0ULL;
    bench_row("symbols", bench_pass(each_symbols, &sum));
    if (bench_grammar_cached())
    {
        bench_row("color", bench_colored("bench-c", s_corpus, s_count, s_repeat, largest));
    }
    bench_rules(s_root, s_corpus, s_count, s_repeat, largest);
    BenchMeasure written;
    const BenchMeasure read = bench_json(&written);
    bench_row("json-read", read);
    bench_row("json-write", written);
    sum = 0ULL;
    bench_row("json-tokens", bench_json_tokens(&sum));
    bench_row("sorted", bench_sorted());
    const BenchCorpus corpus = {s_root, s_paths, s_corpus, s_count, whole, s_repeat};
    bench_row("cells-live", bench_cells());
    bench_row("cell-read-2", bench_files_read_by(&corpus, 2u, 0));
    bench_row("read-1", bench_files_read_by(&corpus, 1u, 1));
    bench_row("read-2", bench_files_read_by(&corpus, 2u, 1));
    bench_row("read-4", bench_files_read_by(&corpus, 4u, 1));
    bench_row("cell-read-4", bench_files_read_by(&corpus, 4u, 0));
    bench_row("cell-read-8", bench_files_read_by(&corpus, 8u, 0));
    bench_row("picked", bench_picked(&corpus));
    bench_row("search", bench_search(&corpus, BENCH_NEEDLE));
    bench_row("search-none", bench_search(&corpus, "zzqqxx_nowhere"));
    return 0;
}
