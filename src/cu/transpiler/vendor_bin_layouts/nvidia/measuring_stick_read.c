// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// measuring_stick_read.c: the listing that nvcc writes of the `measuring_stick` read, kernel by kernel. It is the
// answer key, and the reader compares what the engine builds for each function of the language against it. The
// operations of a kernel are the operations of its instructions, with the guard cut and NOP left out. Each counts as
// many times as the kernel writes it. Where nvcc writes an operation that no form of sass.krs writes, sass.krs falls
// short. The record counts the kernels that hold each such operation.
//
// Given the run of `imp protocol stick engine`, the reader compares each kernel that the run writes through cu.krs
// and sass.krs against nvcc's. It compares the operations nvdisasm reads back from the kernel's encodings against the
// operations of nvcc's listing. A kernel is at parity where the two are the same multiset. The reader also checks the
// read back against the kernel's own text, instruction by instruction. The assembler and the disassembler then agree
// on every operation the comparison counts.
//
// The reader stores each operation as a number, the place of its name in the table of names, and compares it as one.
// It reads every file as the run stores it (qry_member_file_blob), and gives the record to the run's writer.
//
//     orior_measuring_stick_read <nvcc listing> <manifest> <sass.krs> <record> [<engine.tsv> <engine directory>]
#include "../../../../../includes/base/error_frame/error_note.h"
#include "../../../../../includes/file_defs/klang/klang.h"
#include "../../../../../includes/file_defs/qry/writer/qry_member.h"
#include "../../../../../includes/platform/platform.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_types.h"
#include "memoria_operor/memoria_operor.h"
#include "verba_scribo/verba_linea.h"

// the characters Python's split takes as space
static const char s_space[] = " \t\n\r\v\f\x1c\x1d\x1e\x1f";

// the start of each kernel's name
static const char s_prefix[] = "measuring_stick_";

// The bytes of the texts a record holds inline, each with its terminator. A text past its bound ends the run with the
// reason, and the reader never cuts a text short
#define STICK_WORD_BYTES 64u
#define STICK_CATEGORY_BYTES 64u
#define STICK_FUNCTION_BYTES 512u
#define STICK_ANSWER_BYTES 16u
#define STICK_NOTE_BYTES 1024u
#define STICK_INSTRUCTION_BYTES 1024u

// the categories of the stick at max
#define STICK_CATEGORIES_MAX 256u

// a file as the run stores it: its bytes, which the run holds, and their count
typedef struct
{
    const char *bytes;
    embed_word size;
} StickText;

// a piece of a line: its first byte and its bytes
typedef struct
{
    const char *at;
    embed_word length;
} StickPiece;

// one operation written: its name, and its place in the table of names once the table is whole
typedef struct
{
    char text[STICK_WORD_BYTES];
    unsigned int number;
} StickOperation;

// the operations of one text, in their order: `count` of them from `operation`, a range of a cell of the reader's
typedef struct
{
    StickOperation *operation;
    unsigned int count;
} StickOperations;

// a kernel: its name, nvcc's operations, and where the manifest names it, its category and its function
typedef struct
{
    char name[STICK_WORD_BYTES];
    StickOperations operations;
    char category[STICK_CATEGORY_BYTES];
    char function[STICK_FUNCTION_BYTES];
} StickKernel;

// A kernel's line of the engine's run: its answer, its steps and its note. Where it answers, its operations as nvdisasm
// reads them back. Then the count that agree with the lane's text position by position, and the count of the text's
typedef struct
{
    char name[STICK_WORD_BYTES];
    char answer[STICK_ANSWER_BYTES];
    unsigned int steps;
    char note[STICK_NOTE_BYTES];
    StickOperations operations;
    unsigned int agree;
    unsigned int text;
} StickEngine;

// an operation's name in the table of names, in the order of the names
typedef struct
{
    char text[STICK_WORD_BYTES];
} StickName;

static void *stick_allocated(void *pointer);
static void stick_refused(const char *why, const char *piece, embed_word length);
static int stick_text_order(const char *left, const char *right);
static void stick_sorted(void *elements, unsigned int count, embed_word size,
                         int (*order)(const void *left, const void *right));
static StickText stick_text_read(const char *path);
static embed_word stick_line(const StickText *text, embed_word at, StickPiece *line);
static embed_word stick_spaced(const char *text, embed_word length);
static embed_word stick_end_outside(const char *text, embed_word length, const char *set);
static embed_word stick_guard(const char *text, embed_word length);
static embed_word stick_form_guard(const char *text, embed_word length);
static int stick_operation_of(StickPiece line, StickPiece *word);
static int stick_is_nop(StickPiece word);
static void stick_put(char *into, embed_word room, const char *text, embed_word length, const char *what);
static StickOperation *stick_operations_taken(unsigned int count);
static unsigned int stick_cells(StickPiece line, StickPiece *cell, unsigned int max);
static void stick_names_made(void);
static void stick_nvcc_read(const char *path);
static void stick_engine_read(const char *table, const char *directory);
static void stick_ruleset_operations(const char *path);
static const StickEngine *stick_engine_of(const char *name);
static int stick_kernel_order(const void *left, const void *right);
static void stick_escaped(VerbaLinea *line, const char *text);
static void stick_counted(const StickOperations *operations, unsigned int *count);
static void stick_counts_written(VerbaLinea *line, const unsigned int *count, const unsigned int *less);

// The tables the reader keeps, each one cell of the persistent tier taken once at its count. The names are whole after
// the reader reads every text. Each operation's number is then its name's place among them. The listed operations are
// those of nvcc's listing, and each kernel's operations are a range of them. The ruleset's operations are those the
// forms write
static StickName *s_name = EMBED_NULL;

static unsigned int s_names = 0u;

static StickKernel *s_kernel = EMBED_NULL;

static unsigned int s_kernels = 0u;

static StickEngine *s_engine = EMBED_NULL;

static unsigned int s_engines = 0u;

static StickOperations s_listed = {EMBED_NULL, 0u};

static StickOperations s_ruleset = {EMBED_NULL, 0u};

// the record, a movable text that the run's writer gets whole as the read ends
static PlatformText s_record;

// a manifest line: a kernel's name, its category and its function
typedef struct
{
    char name[STICK_WORD_BYTES];
    char category[STICK_CATEGORY_BYTES];
    char function[STICK_FUNCTION_BYTES];
} StickManifest;

// a category of the stick, in the order its first kernel is: its name, its kernels and nvcc's instructions in them
typedef struct
{
    const char *name;
    unsigned int kernels;
    unsigned int instructions;
} StickCategory;

static StickCategory s_category[STICK_CATEGORIES_MAX];
static unsigned int s_categories = 0u;

// a question the engine puts: its note, the kernels that put it, and the first of them
typedef struct
{
    const char *note;
    unsigned int kernels;
    unsigned int first;
} StickNote;

// an operation no form writes: its number, the kernels it is in, and the first of them
typedef struct
{
    unsigned int operation;
    unsigned int kernels;
    unsigned int first;
} StickMissing;

static int manifest_order(const void *left, const void *right)
{
    return stick_text_order(((const StickManifest *)left)->name, ((const StickManifest *)right)->name);
}

// The manifest at `path`, each line `<number>\t<category>\t<function>` past the head, in one cell taken at the count of
// its lines. A kernel the manifest names twice keeps its last line, as the lines go in the order of their kernels, each
// once. The answer is the count of the lines kept
static unsigned int manifest_read(const char *path, StickManifest **manifest)
{
    const StickText text = stick_text_read(path);
    unsigned int lines = 0u;
    for (embed_word at = 0u; at < text.size;)
    {
        StickPiece line;
        at = stick_line(&text, at, &line);
        lines += 1u;
    }
    StickManifest *const read = (StickManifest *)stick_allocated(
        platform_cell_cleared((lines != 0u) ? lines : 1u, EMBED_SIZEOF(StickManifest), platform_place_g_program_owner,
                              PLATFORM_TIER_PERSISTENT));
    unsigned int count = 0u;
    for (embed_word at = 0u; at < text.size;)
    {
        StickPiece line;
        at = stick_line(&text, at, &line);
        StickPiece cell[3];
        if ((stick_cells(line, cell, 3u) != 3u) ||
            ((cell[0].length == 6u) &&
             (EMBED_CALL(memor.cmp, MemoriaCfg, .src = cell[0].at, .other = "number", .bytes = 6u) == 0)))
        {
            continue;
        }
        StickManifest *const one = &read[count];
        VerbaLinea name = mmgr_line_over(one->name, EMBED_SIZEOF(one->name));
        mmgr_line_put(&name, s_prefix);
        (void)mmgr_line_put_n(&name, cell[0].at, cell[0].length);
        if (!mmgr_line_ok(&name))
        {
            stick_refused("a kernel's name passes its room: ", cell[0].at, cell[0].length);
        }
        (void)mmgr_line_finish(&name);
        stick_put(one->category, EMBED_SIZEOF(one->category), cell[1].at, cell[1].length,
                  "a category passes its room: ");
        stick_put(one->function, EMBED_SIZEOF(one->function), cell[2].at, cell[2].length,
                  "a function passes its room: ");
        count += 1u;
    }
    stick_sorted(read, count, EMBED_SIZEOF(StickManifest), manifest_order);
    unsigned int retained = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (((at + 1u) == count) || (manifest_order(&read[at], &read[at + 1u]) != 0))
        {
            read[retained] = read[at];
            retained += 1u;
        }
    }
    *manifest = read;
    return retained;
}

// the manifest's line of the kernel named `name` among the `count` at `manifest`, or EMBED_NULL where it has none
static const StickManifest *manifest_of(const StickManifest *manifest, unsigned int count, const char *name)
{
    unsigned int low = 0u;
    unsigned int high = count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        if (stick_text_order(manifest[middle].name, name) < 0)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    return ((low < count) && (stick_text_order(manifest[low].name, name) == 0)) ? &manifest[low] : EMBED_NULL;
}

// the counts, one for each name of the table, each 0. The caller gives them back before it returns: the temporary
// tier
static unsigned int *counts_taken(void)
{
    return (unsigned int *)stick_allocated(platform_cell_cleared(
        s_names + 1u, EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
}

// 1 where the kernel's line of the engine's run answers
static int engine_answers(const StickEngine *entry)
{
    return (entry != EMBED_NULL) &&
           EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = entry->answer, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                      .other = "answered", .ci = EMBED_FALSE);
}

static int note_text_order(const void *left, const void *right)
{
    return stick_text_order(((const StickNote *)left)->note, ((const StickNote *)right)->note);
}

// the notes in the order of the kernels that put each, the most first, and then of their texts
static int note_rank_order(const void *left, const void *right)
{
    const StickNote *const one = (const StickNote *)left;
    const StickNote *const other = (const StickNote *)right;
    if (one->kernels != other->kernels)
    {
        return (one->kernels > other->kernels) ? -1 : 1;
    }
    return stick_text_order(one->note, other->note);
}

// the operations in the order of the kernels each is in, the most first, and then of their names
static int missing_order(const void *left, const void *right)
{
    const StickMissing *const one = (const StickMissing *)left;
    const StickMissing *const other = (const StickMissing *)right;
    if (one->kernels != other->kernels)
    {
        return (one->kernels > other->kernels) ? -1 : 1;
    }
    return (one->operation == other->operation) ? 0 : ((one->operation < other->operation) ? -1 : 1);
}

// The engine against nvcc: the count of the kernels the engine answers, of those at parity, and of the instructions.
// Then the table of each kernel it answers, then the questions it puts
static void record_engine(const StickKernel *stick, unsigned int sticks, unsigned int *count, unsigned int *other)
{
    VerbaLinea *const line = &s_record.line;
    unsigned int answered = 0u;
    unsigned int parity = 0u;
    unsigned int read_back = 0u;
    unsigned int agree = 0u;
    unsigned int text = 0u;
    for (unsigned int at = 0u; at < sticks; at += 1u)
    {
        const StickEngine *const entry = stick_engine_of(stick[at].name);
        if (!engine_answers(entry))
        {
            continue;
        }
        answered += 1u;
        read_back += entry->operations.count;
        agree += entry->agree;
        text += entry->text;
        stick_counted(&entry->operations, count);
        stick_counted(&stick[at].operations, other);
        parity += (EMBED_CALL(memor.cmp, MemoriaCfg, .src = count, .other = other,
                              .bytes = s_names * EMBED_SIZEOF(unsigned int)) == 0)
                      ? 1u
                      : 0u;
    }
    mmgr_line_put(line, "- kernels the engine answers: ");
    mmgr_line_decimal(line, answered, 1u);
    mmgr_line_put(line, ", of which at parity with nvcc: ");
    mmgr_line_decimal(line, parity, 1u);
    mmgr_line_put(line, "; kernels that put a question: ");
    mmgr_line_decimal(line, sticks - answered, 1u);
    mmgr_line_put(line, "\n- the engine's instructions: ");
    mmgr_line_decimal(line, text, 1u);
    mmgr_line_put(line, " in its lanes' text, ");
    mmgr_line_decimal(line, read_back, 1u);
    mmgr_line_put(line, " read back by nvdisasm, ");
    mmgr_line_decimal(line, agree, 1u);
    mmgr_line_put(line, " of them the operation the text wrote\n\n");
    // a table has its rows, and a table with no row is one line that says so
    mmgr_line_put(line, "## The engine against nvcc\n\nEach kernel the engine answers: its record steps, nvcc's "
                        "instructions and the engine's as nvdisasm reads them back, and the operations only one of the "
                        "two writes, each by how many more times it writes it.\n\n");
    mmgr_line_put(line, (answered != 0u) ? "| kernel | function | steps | nvcc | engine | only nvcc | only "
                                           "the engine |\n|---|---|---|---|---|---|---|\n"
                                         : "The engine answers no kernel.\n");
    const embed_word prefix = EMBED_SIZEOF(s_prefix) - 1u;
    for (unsigned int at = 0u; at < sticks; at += 1u)
    {
        const StickEngine *const entry = stick_engine_of(stick[at].name);
        if (!engine_answers(entry))
        {
            continue;
        }
        stick_counted(&entry->operations, count);
        stick_counted(&stick[at].operations, other);
        mmgr_line_put(line, "| ");
        mmgr_line_put(line, stick[at].name + prefix);
        mmgr_line_put(line, " | `");
        stick_escaped(line, stick[at].function);
        mmgr_line_put(line, "` | ");
        mmgr_line_decimal(line, entry->steps, 1u);
        mmgr_line_put(line, " | ");
        mmgr_line_decimal(line, stick[at].operations.count, 1u);
        mmgr_line_put(line, " | ");
        mmgr_line_decimal(line, entry->operations.count, 1u);
        mmgr_line_put(line, " | ");
        stick_counts_written(line, other, count);
        mmgr_line_put(line, " | ");
        stick_counts_written(line, count, other);
        mmgr_line_put(line, " |\n");
    }
    // The questions the engine puts: each kernel's note that it does not answer, in one cell at the count of the
    // kernels. They go in the order of their texts once. Each run of one text is one question, and its first kernel
    // is the first of the run. The questions then go in the order of their kernels, the most first
    StickNote *const notes = (StickNote *)stick_allocated(platform_cell_cleared(
        sticks + 1u, EMBED_SIZEOF(StickNote), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    unsigned int noted = 0u;
    for (unsigned int at = 0u; at < sticks; at += 1u)
    {
        const StickEngine *const entry = stick_engine_of(stick[at].name);
        if ((entry == EMBED_NULL) || engine_answers(entry))
        {
            continue;
        }
        notes[noted].note = entry->note;
        notes[noted].kernels = 1u;
        notes[noted].first = at;
        noted += 1u;
    }
    stick_sorted(notes, noted, EMBED_SIZEOF(StickNote), note_text_order);
    unsigned int questions = 0u;
    for (unsigned int at = 0u; at < noted; at += 1u)
    {
        if ((questions != 0u) && (note_text_order(&notes[questions - 1u], &notes[at]) == 0))
        {
            notes[questions - 1u].kernels += 1u;
            continue;
        }
        notes[questions] = notes[at];
        questions += 1u;
    }
    stick_sorted(notes, questions, EMBED_SIZEOF(StickNote), note_rank_order);
    mmgr_line_put(line, "\n## The questions the engine puts\n\nEach kernel the engine does not answer, by the question "
                        "it puts.\n\n");
    mmgr_line_put(line, (questions != 0u) ? "| question | kernels | first kernel |\n|---|---|---|\n"
                                          : "The engine puts no question.\n");
    for (unsigned int at = 0u; at < questions; at += 1u)
    {
        mmgr_line_put(line, "| ");
        stick_escaped(line, notes[at].note);
        mmgr_line_put(line, " | ");
        mmgr_line_decimal(line, notes[at].kernels, 1u);
        mmgr_line_put(line, " | ");
        mmgr_line_put(line, stick[notes[at].first].name + prefix);
        mmgr_line_put(line, " |\n");
    }
    mmgr_line_put(line, "\n");
    platform_cell_released(notes, platform_place_g_program_owner);
}

// the line of the category named `name`, put after the categories where they hold none
static StickCategory *category_of(const char *name)
{
    for (unsigned int at = 0u; at < s_categories; at += 1u)
    {
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_category[at].name, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = name, .ci = EMBED_FALSE))
        {
            return &s_category[at];
        }
    }
    if (s_categories == STICK_CATEGORIES_MAX)
    {
        stick_refused("more categories than the table holds: ", name,
                      EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR));
    }
    StickCategory *const category = &s_category[s_categories];
    s_categories += 1u;
    category->name = name;
    category->kernels = 0u;
    category->instructions = 0u;
    return category;
}

int program_main(int argc, char **argv)
{
    if ((argc != 5) && (argc != 7))
    {
        static const char s_usage[] =
            "orior_measuring_stick_read <nvcc listing> <manifest> <sass.krs> <record> [<engine.tsv> <engine "
            "directory>]\n";
        platform_terminal_write(1, s_usage, (unsigned long long)(EMBED_SIZEOF(s_usage) - 1u));
        return 2;
    }
    if (argc == 7)
    {
        stick_engine_read(argv[5], argv[6]);
    }
    stick_nvcc_read(argv[1]);
    // a listing with no kernel is no answer key, and a record of it would take the place of a good one
    if (s_kernels == 0u)
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "orior_measuring_stick_read: the listing ");
        mmgr_line_put(&engine_note.line, argv[1]);
        mmgr_line_put(&engine_note.line, " holds no kernel");
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
        return 1;
    }
    StickManifest *manifest = EMBED_NULL;
    const unsigned int manifests = manifest_read(argv[2], &manifest);
    stick_ruleset_operations(argv[3]);
    stick_names_made();
    // each operation a form of the ruleset writes
    unsigned char *const operations = (unsigned char *)stick_allocated(
        platform_cell_cleared(s_names + 1u, 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    for (unsigned int at = 0u; at < s_ruleset.count; at += 1u)
    {
        operations[s_ruleset.operation[at].number] = 1u;
    }
    // the stick: every kernel of nvcc's listing the manifest names, in the order of their names
    StickKernel *const stick = s_kernel;
    unsigned int sticks = 0u;
    for (unsigned int at = 0u; at < s_kernels; at += 1u)
    {
        const StickManifest *const named = manifest_of(manifest, manifests, s_kernel[at].name);
        if (named == EMBED_NULL)
        {
            continue;
        }
        stick[sticks] = s_kernel[at];
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = stick[sticks].category, .src = named->category,
                   .bytes = EMBED_SIZEOF(stick[sticks].category));
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = stick[sticks].function, .src = named->function,
                   .bytes = EMBED_SIZEOF(stick[sticks].function));
        sticks += 1u;
    }
    // by category, in the order each first is; and each operation no form writes, the kernels it is in
    unsigned int *const missing = counts_taken();
    unsigned int *const missing_first = counts_taken();
    unsigned char *const written = (unsigned char *)stick_allocated(
        platform_cell_cleared(s_names + 1u, 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    unsigned int *const count = counts_taken();
    unsigned int *const other = counts_taken();
    unsigned int instructions = 0u;
    for (unsigned int at = 0u; at < sticks; at += 1u)
    {
        StickCategory *const category = category_of(stick[at].category);
        category->kernels += 1u;
        category->instructions += stick[at].operations.count;
        instructions += stick[at].operations.count;
        stick_counted(&stick[at].operations, count);
        for (unsigned int operation = 0u; operation < s_names; operation += 1u)
        {
            if (count[operation] == 0u)
            {
                continue;
            }
            written[operation] = 1u;
            if (!operations[operation])
            {
                missing_first[operation] = (missing[operation] == 0u) ? at : missing_first[operation];
                missing[operation] += 1u;
            }
        }
    }
    unsigned int writings = 0u;
    unsigned int writing_count = 0u;
    for (unsigned int operation = 0u; operation < s_names; operation += 1u)
    {
        writings += written[operation];
        writing_count += (written[operation] && operations[operation]) ? 1u : 0u;
    }

    platform_text_begun(&s_record, QRY_WRITER_RING_BYTES / 2ULL, platform_place_g_program_owner, PLATFORM_TIER_MOVABLE);
    VerbaLinea *const line = &s_record.line;
    const embed_word prefix = EMBED_SIZEOF(s_prefix) - 1u;
    mmgr_line_put(line, "# The measuring stick: nvcc's listing, the answer key\n\n");
    mmgr_line_put(line, "Written by `imp protocol stick` whole on every run. Each kernel of the measuring stick "
                        "(measuring_stick.py), every function of the CUDA language in a kernel of its own, is compiled "
                        "by nvcc for sm_86 and read here. What the engine builds for each function is compared against "
                        "it, a kernel at parity where the engine's code uses the same operations as nvcc's, each as "
                        "many times.\n\n");
    mmgr_line_put(line, "- kernels: ");
    mmgr_line_decimal(line, sticks, 1u);
    mmgr_line_put(line, "\n- instructions: ");
    mmgr_line_decimal(line, instructions, 1u);
    mmgr_line_put(line, "\n- operations nvcc writes over the stick: ");
    mmgr_line_decimal(line, writings, 1u);
    mmgr_line_put(line, ", of which sass.krs writes ");
    mmgr_line_decimal(line, writing_count, 1u);
    mmgr_line_put(line, "\n\n");
    if (argc == 7)
    {
        record_engine(stick, sticks, count, other);
    }
    mmgr_line_put(line, "## By category\n\n| category | kernels | nvcc instructions |\n|---|---|---|\n");
    for (unsigned int at = 0u; at < s_categories; at += 1u)
    {
        mmgr_line_put(line, "| ");
        mmgr_line_put(line, s_category[at].name);
        mmgr_line_put(line, " | ");
        mmgr_line_decimal(line, s_category[at].kernels, 1u);
        mmgr_line_put(line, " | ");
        mmgr_line_decimal(line, s_category[at].instructions, 1u);
        mmgr_line_put(line, " |\n");
    }
    // the operations no form writes, in one cell at the count of the names, in the order of the kernels each is in
    StickMissing *const unwritten = (StickMissing *)stick_allocated(platform_cell_cleared(
        s_names + 1u, EMBED_SIZEOF(StickMissing), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    unsigned int unwritten_count = 0u;
    for (unsigned int operation = 0u; operation < s_names; operation += 1u)
    {
        if (missing[operation] != 0u)
        {
            unwritten[unwritten_count].operation = operation;
            unwritten[unwritten_count].kernels = missing[operation];
            unwritten[unwritten_count].first = missing_first[operation];
            unwritten_count += 1u;
        }
    }
    stick_sorted(unwritten, unwritten_count, EMBED_SIZEOF(StickMissing), missing_order);
    mmgr_line_put(line, "\n## Operations nvcc writes that no form of sass.krs writes\n\n");
    mmgr_line_put(line, (unwritten_count != 0u) ? "| operation | kernels it is in | first kernel | its function |\n"
                                                  "|---|---|---|---|\n"
                                                : "Every operation nvcc writes, a form of sass.krs writes.\n");
    for (unsigned int at = 0u; at < unwritten_count; at += 1u)
    {
        const StickKernel *const first = &stick[unwritten[at].first];
        mmgr_line_put(line, "| `");
        mmgr_line_put(line, s_name[unwritten[at].operation].text);
        mmgr_line_put(line, "` | ");
        mmgr_line_decimal(line, unwritten[at].kernels, 1u);
        mmgr_line_put(line, " | ");
        mmgr_line_put(line, first->name + prefix);
        mmgr_line_put(line, " | `");
        stick_escaped(line, first->function);
        mmgr_line_put(line, "` |\n");
    }
    platform_cell_released(unwritten, platform_place_g_program_owner);
    mmgr_line_put(
        line, "\n## Every kernel\n\n| kernel | category | function | nvcc | its operations |\n|---|---|---|---|---|\n");
    for (unsigned int at = 0u; at < sticks; at += 1u)
    {
        mmgr_line_put(line, "| ");
        mmgr_line_put(line, stick[at].name + prefix);
        mmgr_line_put(line, " | ");
        mmgr_line_put(line, stick[at].category);
        mmgr_line_put(line, " | `");
        stick_escaped(line, stick[at].function);
        mmgr_line_put(line, "` | ");
        mmgr_line_decimal(line, stick[at].operations.count, 1u);
        mmgr_line_put(line, " | ");
        stick_counted(&stick[at].operations, count);
        stick_counts_written(line, count, EMBED_NULL);
        mmgr_line_put(line, " |\n");
    }
    const int whole = mmgr_line_ok(line) != 0;
    const char *const bytes = platform_text_bytes(&s_record);
    const int filed = whole && (bytes != EMBED_NULL) && qry_member_filed(argv[4], bytes, platform_text_size(&s_record));
    platform_text_ended(&s_record);
    platform_cell_released(other, platform_place_g_program_owner);
    platform_cell_released(count, platform_place_g_program_owner);
    platform_cell_released(written, platform_place_g_program_owner);
    platform_cell_released(missing_first, platform_place_g_program_owner);
    platform_cell_released(missing, platform_place_g_program_owner);
    platform_cell_released(operations, platform_place_g_program_owner);
    if (!filed)
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "orior_measuring_stick_read: the record ");
        mmgr_line_put(&engine_note.line, argv[4]);
        mmgr_line_put(&engine_note.line, " was not written");
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
        return 1;
    }
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "measuring stick: ");
    mmgr_line_decimal(output_line, sticks, 1u);
    mmgr_line_put(output_line, " kernels, ");
    mmgr_line_decimal(output_line, instructions, 1u);
    mmgr_line_put(output_line, " instructions in nvcc's listing, ");
    mmgr_line_decimal(output_line, writings, 1u);
    mmgr_line_put(output_line, " operations, ");
    mmgr_line_decimal(output_line, writing_count, 1u);
    mmgr_line_put(output_line, " of them written by sass.krs");
    mmgr_line_ch(output_line, '\n');
    platform_line_out_ended();
    return 0;
}

// The names. They are a refusal, the order of two texts and a sort, a file read and its lines, and the space.
// Also a guard and a form's guard, the operation of a line, and a text put in its record. Last, the cells of a line,
// and the table of names made.

// `why`, then the `length` bytes at `piece`, written to the errors, and the run ended
static void stick_refused(const char *why, const char *piece, embed_word length)
{
    static const char s_head[] = "orior_measuring_stick_read: ";
    platform_terminal_write(1, s_head, (unsigned long long)(EMBED_SIZEOF(s_head) - 1u));
    platform_terminal_write(
        1, why,
        (unsigned long long)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = why, .cap = PLATFORM_TEXT_TO_TERMINATOR));
    platform_terminal_write(1, piece, (unsigned long long)length);
    platform_terminal_write(1, "\n", 1ULL);
    platform_process_ended(2);
}

// `pointer`, or the run ended where the pool gave no cell
static void *stick_allocated(void *pointer)
{
    if (pointer == EMBED_NULL)
    {
        stick_refused("the pool gave no cell", "", 0u);
    }
    return pointer;
}

// the order of the terminated texts `left` and `right`: below 0 where `left` comes first, 0 where they are the same,
// above 0 where `right` does
static int stick_text_order(const char *left, const char *right)
{
    const embed_word left_length =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = left, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    const embed_word right_length =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = right, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    const embed_word reach = ((left_length < right_length) ? left_length : right_length) + 1u;
    const embed_word differs =
        EMBED_CALL(cellul.diff, CatenaFinitaCfg, .src = left, .cap = reach, .other = right, .ci = EMBED_FALSE);
    if (differs >= reach)
    {
        return 0;
    }
    // a byte of a text read as unsigned, and its order as a signed count
    return (int)(unsigned char)left[differs] - (int)(unsigned char)right[differs];
}

// The `count` elements of `size` bytes at `elements` put in the order of `order`, stable. The sort goes through a spare
// cell of the temporary tier, which goes back as the sort ends
static void stick_sorted(void *elements, unsigned int count, embed_word size,
                         int (*order)(const void *left, const void *right))
{
    if (count < 2u)
    {
        return;
    }
    void *const spare = stick_allocated(platform_cell_taken((unsigned long long)count * (unsigned long long)size,
                                                            platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = elements, .bytes = size, .scratch = spare, .count = count,
                     .order = order);
    platform_cell_released(spare, platform_place_g_program_owner);
}

// the file at `path` as the run stores it (qry_member_file_blob). A file that is neither the run's nor the disk's is
// empty, and the reader reads no line of it
static StickText stick_text_read(const char *path)
{
    const unsigned char *bytes = EMBED_NULL;
    unsigned long long size = 0ULL;
    StickText text = {"", 0u};
    if (qry_member_file_blob(path, &bytes, &size) && (bytes != EMBED_NULL))
    {
        text.bytes = (const char *)bytes;
        // a file the run holds whole is at max what an embed_word counts
        text.size = (embed_word)size;
    }
    return text;
}

// The line of `text` at `at` into `line`, and the place of the line after it. The line ends at its newline, with one
// carriage return before it cut. A line also ends at a byte 0, as a terminated text ends there
static embed_word stick_line(const StickText *text, embed_word at, StickPiece *line)
{
    const char *const start = &text->bytes[at];
    const char *const newline =
        (const char *)EMBED_CALL(memor.chr, MemoriaCfg, .src = start, .bytes = text->size - at, .val = '\n');
    // the newline lies within the text, at or past the line's start
    embed_word length = (newline != EMBED_NULL) ? (embed_word)(newline - start) : (text->size - at);
    const embed_word next = at + length + ((newline != EMBED_NULL) ? 1u : 0u);
    length -= ((length != 0u) && (start[length - 1u] == '\r')) ? 1u : 0u;
    const char *const zero = (const char *)EMBED_CALL(memor.chr, MemoriaCfg, .src = start, .bytes = length, .val = 0);
    // a byte 0 lies within the line
    line->at = start;
    line->length = (zero != EMBED_NULL) ? (embed_word)(zero - start) : length;
    return next;
}

// the bytes of space at the start of the `length` bytes at `text`
static embed_word stick_spaced(const char *text, embed_word length)
{
    return EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = text, .cap = length, .other = s_space);
}

// The end of the last run of bytes outside `set` in the `length` bytes at `text`, or 0 where every byte is in `set`.
// The walk jumps from run to run, and the end leaves out the bytes of `set` after that run
static embed_word stick_end_outside(const char *text, embed_word length, const char *set)
{
    embed_word end = 0u;
    embed_word at = 0u;
    while (at < length)
    {
        const embed_word run =
            EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = &text[at], .cap = length - at, .other = set);
        at += run;
        end = (run != 0u) ? at : end;
        const embed_word inside =
            EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = &text[at], .cap = length - at, .other = set);
        at += inside;
        if ((run == 0u) && (inside == 0u))
        {
            break;
        }
    }
    return end;
}

// the bytes of a guard at the start of the `length` bytes at `text`, `@!?U?P[T0-9]+` and the space after it, or 0
// where none is there
static embed_word stick_guard(const char *text, embed_word length)
{
    if ((length == 0u) || (text[0] != '@'))
    {
        return 0u;
    }
    embed_word at = 1u;
    at += ((at < length) && (text[at] == '!')) ? 1u : 0u;
    at += ((at < length) && (text[at] == 'U')) ? 1u : 0u;
    if ((at >= length) || (text[at] != 'P'))
    {
        return 0u;
    }
    at += 1u;
    const embed_word marks =
        EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = &text[at], .cap = length - at, .other = "T0123456789");
    const embed_word space = (marks != 0u) ? stick_spaced(&text[at + marks], length - at - marks) : 0u;
    return (space != 0u) ? (at + marks + space) : 0u;
}

// the bytes of a form's guard at the start of the `length` bytes at `text`, `@!?{?[A-Za-z0-9_]+}?` and the space after
// it, or 0 where none is there
static embed_word stick_form_guard(const char *text, embed_word length)
{
    if ((length == 0u) || (text[0] != '@'))
    {
        return 0u;
    }
    embed_word at = 1u;
    at += ((at < length) && (text[at] == '!')) ? 1u : 0u;
    at += ((at < length) && (text[at] == '{')) ? 1u : 0u;
    const embed_word name = EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = &text[at], .cap = length - at,
                                       .other = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_");
    if (name == 0u)
    {
        return 0u;
    }
    at += name;
    at += ((at < length) && (text[at] == '}')) ? 1u : 0u;
    const embed_word space = stick_spaced(&text[at], length - at);
    return (space != 0u) ? (at + space) : 0u;
}

// 1 with the operation of the instruction line `line` of a listing into `word`, 0 where the line holds none. The line
// is its hex in a block comment, then the instruction up to its `;`. The code cuts the instruction's guard, and its
// first word is the operation
static int stick_operation_of(StickPiece line, StickPiece *word)
{
    const char *const text = line.at;
    const embed_word length = line.length;
    embed_word at = stick_spaced(text, length);
    if (((at + 2u) > length) || (text[at] != '/') || (text[at + 1u] != '*'))
    {
        return 0;
    }
    at += 2u;
    const embed_word digits =
        EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = &text[at], .cap = length - at, .other = "0123456789abcdef");
    at += digits;
    if ((digits < 4u) || ((at + 2u) > length) || (text[at] != '*') || (text[at + 1u] != '/'))
    {
        return 0;
    }
    at += 2u;
    const embed_word space = stick_spaced(&text[at], length - at);
    at += space;
    const char *const semicolon =
        EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = &text[at], .cap = length - at, .byte = (embed_u8)';');
    if ((space == 0u) || (semicolon == EMBED_NULL))
    {
        return 0;
    }
    // the instruction, the space before its `;` cut; the `;` lies within the line, at or past `at`
    const char *const instruction = &text[at];
    const embed_word size = stick_end_outside(instruction, (embed_word)(semicolon - instruction), s_space);
    const embed_word guard = stick_guard(instruction, size);
    const embed_word spaced = guard + stick_spaced(&instruction[guard], size - guard);
    const embed_word first = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = &instruction[spaced],
                                        .cap = size - spaced, .other = s_space);
    word->at = &instruction[spaced];
    word->length = first;
    return first != 0u;
}

// 1 where `word` is NOP
static int stick_is_nop(StickPiece word)
{
    return (word.length == 3u) && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = word.at, .other = "NOP", .bytes = 3u) == 0);
}

// The `length` bytes at `text` put into the `room` bytes at `into`, terminated. A text past the room ends the run, with
// `what` and the text as the reason
static void stick_put(char *into, embed_word room, const char *text, embed_word length, const char *what)
{
    if (length >= room)
    {
        stick_refused(what, text, length);
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = into, .src = text, .bytes = length);
    into[length] = '\0';
}

// `count` operations in one cell of the persistent tier, at least one
static StickOperation *stick_operations_taken(unsigned int count)
{
    return (StickOperation *)stick_allocated(
        platform_cell_cleared((count != 0u) ? count : 1u, EMBED_SIZEOF(StickOperation), platform_place_g_program_owner,
                              PLATFORM_TIER_PERSISTENT));
}

// The tab-apart cells of `line`, at max `max` of them, and the last has the rest of the line. The answer is their
// count, each cell a piece of the line at `cell`
static unsigned int stick_cells(StickPiece line, StickPiece *cell, unsigned int max)
{
    unsigned int count = 0u;
    embed_word at = 0u;
    while (count < max)
    {
        const embed_word rest = line.length - at;
        const embed_word length = ((count + 1u) == max) ? rest
                                                        : EMBED_CALL(cellul.span_not, CatenaFinitaCfg,
                                                                     .src = &line.at[at], .cap = rest, .other = "\t");
        cell[count].at = &line.at[at];
        cell[count].length = length;
        count += 1u;
        if (((at + length) >= line.length) || (line.at[at + length] != '\t'))
        {
            break;
        }
        at += length + 1u;
    }
    return count;
}

static int names_order(const void *left, const void *right)
{
    return stick_text_order(((const StickName *)left)->text, ((const StickName *)right)->text);
}

// the place of the name `text` among the names, which hold it
static unsigned int names_place(const char *text)
{
    unsigned int low = 0u;
    unsigned int high = s_names;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        if (stick_text_order(s_name[middle].text, text) < 0)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    return low;
}

// the names of `operations` put at `names` from `*count`, and `*count` past them
static void names_gathered(const StickOperations *operations, StickName *names, unsigned int *count)
{
    for (unsigned int at = 0u; at < operations->count; at += 1u)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = names[*count].text, .src = operations->operation[at].text,
                   .bytes = EMBED_SIZEOF(names[*count].text));
        *count += 1u;
    }
}

// each operation of `operations` numbered by its name's place among the names
static void names_numbered(StickOperations *operations)
{
    for (unsigned int at = 0u; at < operations->count; at += 1u)
    {
        operations->operation[at].number = names_place(operations->operation[at].text);
    }
}

// The table of names: every name the listing, the forms and the engine's read back write, in one cell at their count.
// The code sorts them once and keeps each once. Then each operation gets its name's place in the table as its number
static void stick_names_made(void)
{
    unsigned int total = s_listed.count + s_ruleset.count;
    for (unsigned int engine = 0u; engine < s_engines; engine += 1u)
    {
        total += s_engine[engine].operations.count;
    }
    s_name = (StickName *)stick_allocated(platform_cell_cleared(
        (total != 0u) ? total : 1u, EMBED_SIZEOF(StickName), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT));
    unsigned int count = 0u;
    names_gathered(&s_listed, s_name, &count);
    names_gathered(&s_ruleset, s_name, &count);
    for (unsigned int engine = 0u; engine < s_engines; engine += 1u)
    {
        names_gathered(&s_engine[engine].operations, s_name, &count);
    }
    stick_sorted(s_name, count, EMBED_SIZEOF(StickName), names_order);
    unsigned int retained = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if ((retained == 0u) || (stick_text_order(s_name[retained - 1u].text, s_name[at].text) != 0))
        {
            s_name[retained] = s_name[at];
            retained += 1u;
        }
    }
    s_names = retained;
    names_numbered(&s_listed);
    names_numbered(&s_ruleset);
    for (unsigned int engine = 0u; engine < s_engines; engine += 1u)
    {
        names_numbered(&s_engine[engine].operations);
    }
}

// The engine. It holds nvcc's listing read and its operations, the lane operations, and the engine's writing
// read. Also the ruleset's operations, the engine of a kernel, the orders, and the counts written.

// 1 with the name of the kernel that the line `line` of nvcc's listing opens into `name`, `Function : <name>`, 0 where
// the line opens none
static int engine_function(StickPiece line, StickPiece *name)
{
    static const char s_function[] = "Function : ";
    const embed_word spaced = stick_spaced(line.at, line.length);
    const embed_word opening = EMBED_SIZEOF(s_function) - 1u;
    if (((spaced + opening) > line.length) ||
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = &line.at[spaced], .other = s_function, .bytes = opening) != 0))
    {
        return 0;
    }
    name->at = &line.at[spaced + opening];
    name->length = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = name->at, .cap = line.length - spaced - opening,
                              .other = s_space);
    return name->length != 0u;
}

// The kernels of the `text` of nvcc's listing and their operations, NOP left out, counted where `filling` is 0 and
// written where it is 1. The operations before the first kernel belong to none, and the reader leaves them out
static void engine_listing_made(const StickText *text, int filling, unsigned int *kernels, unsigned int *operations)
{
    *kernels = 0u;
    *operations = 0u;
    StickKernel *kernel = EMBED_NULL;
    for (embed_word at = 0u; at < text->size;)
    {
        StickPiece line;
        at = stick_line(text, at, &line);
        StickPiece piece;
        if (engine_function(line, &piece))
        {
            if (filling)
            {
                kernel = &s_kernel[*kernels];
                stick_put(kernel->name, EMBED_SIZEOF(kernel->name), piece.at, piece.length,
                          "a kernel's name passes its room: ");
                kernel->operations.operation = &s_listed.operation[*operations];
                kernel->operations.count = 0u;
            }
            *kernels += 1u;
            continue;
        }
        if ((*kernels == 0u) || !stick_operation_of(line, &piece) || stick_is_nop(piece))
        {
            continue;
        }
        if (filling)
        {
            StickOperation *const operation = &s_listed.operation[*operations];
            stick_put(operation->text, EMBED_SIZEOF(operation->text), piece.at, piece.length,
                      "an operation's name passes its room: ");
            kernel->operations.count += 1u;
        }
        *operations += 1u;
    }
}

// Each kernel's operations from cuobjdump's listing at `path`, NOP left out. A kernel that the listing names twice
// keeps the operations of the last, as the kernels go in the order of their names, each once
static void stick_nvcc_read(const char *path)
{
    const StickText text = stick_text_read(path);
    unsigned int kernels = 0u;
    unsigned int operations = 0u;
    engine_listing_made(&text, 0, &kernels, &operations);
    s_kernel =
        (StickKernel *)stick_allocated(platform_cell_cleared((kernels != 0u) ? kernels : 1u, EMBED_SIZEOF(StickKernel),
                                                             platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT));
    s_listed.operation = stick_operations_taken(operations);
    engine_listing_made(&text, 1, &s_kernels, &s_listed.count);
    stick_sorted(s_kernel, s_kernels, EMBED_SIZEOF(StickKernel), stick_kernel_order);
    unsigned int retained = 0u;
    for (unsigned int at = 0u; at < s_kernels; at += 1u)
    {
        const int last = ((at + 1u) == s_kernels) || (stick_kernel_order(&s_kernel[at], &s_kernel[at + 1u]) != 0);
        if (last)
        {
            s_kernel[retained] = s_kernel[at];
            retained += 1u;
        }
    }
    s_kernels = retained;
}

// The operations of the `text` of a listing nvdisasm wrote, in order, NOP left out: their count. They go at
// `operations` where it is not EMBED_NULL
static unsigned int engine_listed_operations(const StickText *text, StickOperation *operations)
{
    unsigned int count = 0u;
    for (embed_word at = 0u; at < text->size;)
    {
        StickPiece line;
        at = stick_line(text, at, &line);
        StickPiece word;
        if (!stick_operation_of(line, &word) || stick_is_nop(word))
        {
            continue;
        }
        if (operations != EMBED_NULL)
        {
            stick_put(operations[count].text, EMBED_SIZEOF(operations[count].text), word.at, word.length,
                      "an operation's name passes its room: ");
        }
        count += 1u;
    }
    return count;
}

// 1 with the operation of the line `line` of a lane's text into `word`, 0 where the line is space, a comment, a
// directive or a label. The operation is the instruction's first word, its guard and its `;` cut
static int engine_lane_operation(StickPiece line, StickPiece *word)
{
    const embed_word spaced = stick_spaced(line.at, line.length);
    const char *const text = &line.at[spaced];
    const embed_word length = stick_end_outside(text, line.length - spaced, s_space);
    if ((length == 0u) || ((length >= 2u) && (text[0] == '/') && (text[1] == '/')) || (text[0] == '.') ||
        (text[length - 1u] == ':'))
    {
        return 0;
    }
    const embed_word guard = stick_guard(text, length);
    const embed_word characters =
        EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = &text[guard], .cap = length - guard, .other = s_space);
    word->at = &text[guard];
    word->length = stick_end_outside(word->at, characters, ";");
    return 1;
}

// The operations of the lane's text at `path`, NOP left out, against `operations`, position by position: the count of
// them into `text`, and the count that agree into `agree`
static void engine_lane_against(const char *path, const StickOperations *operations, unsigned int *text,
                                unsigned int *agree)
{
    const StickText lane_text = stick_text_read(path);
    *text = 0u;
    *agree = 0u;
    for (embed_word at = 0u; at < lane_text.size;)
    {
        StickPiece line;
        at = stick_line(&lane_text, at, &line);
        StickPiece word;
        if (!engine_lane_operation(line, &word) || stick_is_nop(word))
        {
            continue;
        }
        if (*text < operations->count)
        {
            const char *const listed = operations->operation[*text].text;
            const embed_word size = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = listed, .cap = STICK_WORD_BYTES);
            *agree += ((size == word.length) &&
                       (EMBED_CALL(memor.cmp, MemoriaCfg, .src = listed, .other = word.at, .bytes = size) == 0))
                          ? 1u
                          : 0u;
        }
        *text += 1u;
    }
}

// the path `<directory>/<number><suffix>` put into the `room` bytes at `path`
static void engine_path(char *path, embed_word room, const char *directory, StickPiece number, const char *suffix)
{
    VerbaLinea line = mmgr_line_over(path, room);
    mmgr_line_put(&line, directory);
    mmgr_line_put(&line, "/");
    (void)mmgr_line_put_n(&line, number.at, number.length);
    mmgr_line_put(&line, suffix);
    if (!mmgr_line_ok(&line))
    {
        stick_refused("a path passes its room: ", directory,
                      EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = directory, .cap = PLATFORM_TEXT_TO_TERMINATOR));
    }
    (void)mmgr_line_finish(&line);
}

// 1 where the `length` bytes at `text` are the terminated `word`
static int engine_is(StickPiece piece, const char *word)
{
    const embed_word size = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = word, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    return (piece.length == size) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = piece.at, .other = word, .bytes = size) == 0);
}

static int engine_order(const void *left, const void *right)
{
    return stick_text_order(((const StickEngine *)left)->name, ((const StickEngine *)right)->name);
}

// One line of the engine's run, `line`, read into `entry`: 1, or 0 where the line is the head or no line of five
// cells. Where the kernel answers, its operations as nvdisasm reads them back from `directory` and how many agree with
// the lane's text, position by position
static int engine_line_read(StickPiece line, const char *directory, StickEngine *entry)
{
    StickPiece cell[5];
    if ((stick_cells(line, cell, 5u) != 5u) || engine_is(cell[0], "number"))
    {
        return 0;
    }
    VerbaLinea name = mmgr_line_over(entry->name, EMBED_SIZEOF(entry->name));
    mmgr_line_put(&name, s_prefix);
    (void)mmgr_line_put_n(&name, cell[0].at, cell[0].length);
    if (!mmgr_line_ok(&name))
    {
        stick_refused("a kernel's name passes its room: ", cell[0].at, cell[0].length);
    }
    (void)mmgr_line_finish(&name);
    stick_put(entry->answer, EMBED_SIZEOF(entry->answer), cell[1].at, cell[1].length, "an answer passes its room: ");
    // a count of steps is far below 2^32, and the tab after it ends the read of its digits
    entry->steps =
        (unsigned int)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = cell[2].at, .end = EMBED_NULL, .base = 10);
    stick_put(entry->note, EMBED_SIZEOF(entry->note), cell[4].at, cell[4].length, "a note passes its room: ");
    entry->operations.operation = EMBED_NULL;
    entry->operations.count = 0u;
    entry->agree = 0u;
    entry->text = 0u;
    if (!engine_is(cell[1], "answered"))
    {
        return 1;
    }
    char path[PLATFORM_PATH_BYTES];
    engine_path(path, EMBED_SIZEOF(path), directory, cell[0], ".dis");
    const StickText listing = stick_text_read(path);
    const unsigned int count = engine_listed_operations(&listing, EMBED_NULL);
    entry->operations.operation = stick_operations_taken(count);
    entry->operations.count = engine_listed_operations(&listing, entry->operations.operation);
    engine_path(path, EMBED_SIZEOF(path), directory, cell[0], ".sass");
    engine_lane_against(path, &entry->operations, &entry->text, &entry->agree);
    return 1;
}

// Each kernel's line of the engine's run at `table`, in one cell taken at the count of its lines. A kernel that the
// table names twice keeps its last line, as the lines go in the order of their kernels, each once
static void stick_engine_read(const char *table, const char *directory)
{
    const StickText text = stick_text_read(table);
    unsigned int lines = 0u;
    for (embed_word at = 0u; at < text.size;)
    {
        StickPiece line;
        at = stick_line(&text, at, &line);
        lines += 1u;
    }
    s_engine =
        (StickEngine *)stick_allocated(platform_cell_cleared((lines != 0u) ? lines : 1u, EMBED_SIZEOF(StickEngine),
                                                             platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT));
    s_engines = 0u;
    for (embed_word at = 0u; at < text.size;)
    {
        StickPiece line;
        at = stick_line(&text, at, &line);
        s_engines += engine_line_read(line, directory, &s_engine[s_engines]) ? 1u : 0u;
    }
    stick_sorted(s_engine, s_engines, EMBED_SIZEOF(StickEngine), engine_order);
    unsigned int retained = 0u;
    for (unsigned int at = 0u; at < s_engines; at += 1u)
    {
        const int last = ((at + 1u) == s_engines) || (engine_order(&s_engine[at], &s_engine[at + 1u]) != 0);
        if (last)
        {
            s_engine[retained] = s_engine[at];
            retained += 1u;
        }
    }
    s_engines = retained;
}

// The operation that one instruction of a form's text writes, the `length` bytes at `text`, into `word`: 1, or 0
// where it writes none. A written tab is a space. The code cuts the space at either end and the guard, and a comment, a
// directive and a label write none. The operation is the first word, its `;` cut
static int engine_form_operation(const char *text, embed_word length, char *room, embed_word room_bytes,
                                 StickPiece *word)
{
    VerbaLinea line = mmgr_line_over(room, room_bytes);
    embed_word at = 0u;
    while (at < length)
    {
        const char *const tab = EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = &text[at], .cap = length - at,
                                           .other = "\\t", .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE);
        // a found tab lies within the instruction, at or past `at`
        const embed_word run = (tab != EMBED_NULL) ? (embed_word)(tab - &text[at]) : (length - at);
        (void)mmgr_line_put_n(&line, &text[at], run);
        at += run;
        if (tab != EMBED_NULL)
        {
            mmgr_line_ch(&line, ' ');
            at += 2u;
        }
    }
    if (!mmgr_line_ok(&line))
    {
        stick_refused("an instruction of a form passes its room: ", text, length);
    }
    const embed_word size = line.at;
    (void)mmgr_line_finish(&line);
    const embed_word spaced = stick_spaced(room, size);
    const char *const start = &room[spaced];
    const embed_word trimmed = stick_end_outside(start, size - spaced, s_space);
    const embed_word guard = stick_form_guard(start, trimmed);
    const char *const first = &start[guard];
    const embed_word words = trimmed - guard;
    if ((words == 0u) || ((words >= 2u) && (first[0] == '/') && (first[1] == '/')) || (first[0] == '.') ||
        (first[words - 1u] == ':'))
    {
        return 0;
    }
    const embed_word characters =
        EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = first, .cap = words, .other = s_space);
    word->at = first;
    word->length = stick_end_outside(first, characters, ";");
    return word->length != 0u;
}

// The operations that the form line `line` writes, counted into `*count`, and put at `operations` from `*count` where
// it is not EMBED_NULL. A form line is `form <name> ... = <text>`, and its text's instructions are apart by a written
// newline
static void engine_form_line(StickPiece line, StickOperation *operations, unsigned int *count)
{
    static const char s_form[] = "form ";
    if ((line.length < (EMBED_SIZEOF(s_form) - 1u)) ||
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = line.at, .other = s_form, .bytes = EMBED_SIZEOF(s_form) - 1u) != 0))
    {
        return;
    }
    const char *const equals = EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = line.at, .cap = line.length,
                                          .other = " = ", .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE);
    if (equals == EMBED_NULL)
    {
        return;
    }
    // the ` = ` lies within the line
    embed_word at = (embed_word)(equals - line.at) + 3u;
    for (;;)
    {
        const char *const newline =
            EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = &line.at[at], .cap = line.length - at, .other = "\\n",
                       .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE);
        // a found newline lies within the line, at or past `at`
        const embed_word length = (newline != EMBED_NULL) ? (embed_word)(newline - &line.at[at]) : (line.length - at);
        char room[STICK_INSTRUCTION_BYTES];
        StickPiece word;
        if (engine_form_operation(&line.at[at], length, room, EMBED_SIZEOF(room), &word))
        {
            if (operations != EMBED_NULL)
            {
                stick_put(operations[*count].text, EMBED_SIZEOF(operations[*count].text), word.at, word.length,
                          "an operation's name passes its room: ");
            }
            *count += 1u;
        }
        if (newline == EMBED_NULL)
        {
            break;
        }
        at += length + 2u;
    }
}

// the start of the line that holds the place `at` of `text`
static embed_word engine_line_start(const StickText *text, embed_word at)
{
    const char *const newline =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = text->bytes, .cap = at, .byte = (embed_u8)'\n');
    // a found newline lies before `at`
    return (newline != EMBED_NULL) ? ((embed_word)(newline - text->bytes) + 1u) : 0u;
}

// the start of the line after the one that holds the place `at` of `text`, or the end of the text
static embed_word engine_line_next(const StickText *text, embed_word at)
{
    const char *const newline =
        (const char *)EMBED_CALL(memor.chr, MemoriaCfg, .src = &text->bytes[at], .bytes = text->size - at, .val = '\n');
    // a found newline lies at or past `at`
    return (newline != EMBED_NULL) ? ((embed_word)(newline - text->bytes) + 1u) : text->size;
}

// The operations the form lines of `text` write, from the place `from` to the place `past`, counted into `*count` and
// put at `operations` where it is not EMBED_NULL
static void engine_form_lines(const StickText *text, embed_word from, embed_word past, StickOperation *operations,
                              unsigned int *count)
{
    for (embed_word at = from; at < past;)
    {
        StickPiece line;
        at = stick_line(text, at, &line);
        engine_form_line(line, operations, count);
    }
}

// The operations of the four texts at `texts`: the first two whole, a .krs each, and the blocks of the ruleset's
// language of the last two. Each block runs from the line after its opener to the line of its closer. The count goes
// into `*count`, and the operations at `operations` where it is not EMBED_NULL
static void engine_rulesets_made(const StickText *texts, StickOperation *operations, unsigned int *count)
{
    *count = 0u;
    for (unsigned int file = 0u; file < 4u; file += 1u)
    {
        const StickText *const text = &texts[file];
        if (file < 2u)
        {
            engine_form_lines(text, 0u, text->size, operations, count);
            continue;
        }
        embed_word from = 0u;
        KlangBlock block;
        while ((from < text->size) && klang_block_find(text->bytes, text->size, from, "krs", &block))
        {
            const embed_word opener = engine_line_start(text, block.opened);
            const embed_word first = engine_line_next(text, block.opened);
            const embed_word closer = engine_line_start(text, block.text_end);
            engine_form_lines(text, first, (closer > first) ? closer : first, operations, count);
            const embed_word past = (closer > opener) ? closer : first;
            from = (past > from) ? past : engine_line_next(text, from);
        }
    }
}

// The operations the SASS ruleset's forms write, each instruction of each form's text, its guard cut, into s_ruleset.
// The forms are those of sass.krs at `path`, then those of sm_86.krs beside it. Then those of the blocks of the
// ruleset's language of sm_86.kdm and of sass.ksc beside it
static void stick_ruleset_operations(const char *path)
{
    // the folder sass.krs is in, to its last separator, and its stem, to the dot of its extension
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = path, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    const char *const forward = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = path, .cap = length, .byte = '/');
    const char *const back = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = path, .cap = length, .byte = '\\');
    const char *const slash = ((forward != EMBED_NULL) && ((back == EMBED_NULL) || (forward > back))) ? forward : back;
    // the separator and the dot lie within the path
    const embed_word folder = (slash != EMBED_NULL) ? (embed_word)(slash - path) : 0u;
    const char *const dot = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = path, .cap = length, .byte = '.');
    const embed_word stem =
        ((dot != EMBED_NULL) && ((slash == EMBED_NULL) || (dot > slash))) ? (embed_word)(dot - path) : length;
    static const char *const s_beside[3] = {"sm_86.krs", "sm_86.kdm", ".ksc"};
    char files[4][PLATFORM_PATH_BYTES];
    for (unsigned int file = 0u; file < 4u; file += 1u)
    {
        VerbaLinea line = mmgr_line_over(files[file], EMBED_SIZEOF(files[file]));
        if (file == 0u)
        {
            mmgr_line_put(&line, path);
        }
        else if (file < 3u)
        {
            (void)mmgr_line_put_n(&line, path, folder);
            mmgr_line_put(&line, (slash != EMBED_NULL) ? "/" : "");
            mmgr_line_put(&line, s_beside[file - 1u]);
        }
        else
        {
            (void)mmgr_line_put_n(&line, path, stem);
            mmgr_line_put(&line, s_beside[2]);
        }
        if (!mmgr_line_ok(&line))
        {
            stick_refused("a path passes its room: ", path, length);
        }
        (void)mmgr_line_finish(&line);
    }
    StickText texts[4];
    for (unsigned int file = 0u; file < 4u; file += 1u)
    {
        texts[file] = stick_text_read(files[file]);
    }
    unsigned int count = 0u;
    engine_rulesets_made(texts, EMBED_NULL, &count);
    s_ruleset.operation = stick_operations_taken(count);
    engine_rulesets_made(texts, s_ruleset.operation, &s_ruleset.count);
}

// the line of the engine's run for the kernel named `name`, or EMBED_NULL where the run has none
static const StickEngine *stick_engine_of(const char *name)
{
    unsigned int low = 0u;
    unsigned int high = s_engines;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        if (stick_text_order(s_engine[middle].name, name) < 0)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    return ((low < s_engines) && (stick_text_order(s_engine[low].name, name) == 0)) ? &s_engine[low] : EMBED_NULL;
}

// <0, 0 or >0 as the kernel at `left` is named before, with or after the one at `right`
static int stick_kernel_order(const void *left, const void *right)
{
    return stick_text_order(((const StickKernel *)left)->name, ((const StickKernel *)right)->name);
}

// `text` with every `|` written `\|`, put on `line`
static void stick_escaped(VerbaLinea *line, const char *text)
{
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    embed_word at = 0u;
    while (at < length)
    {
        const embed_word run =
            EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = &text[at], .cap = length - at, .other = "|");
        (void)mmgr_line_put_n(line, &text[at], run);
        at += run;
        if (at < length)
        {
            mmgr_line_put(line, "\\|");
            at += 1u;
        }
    }
}

// the count of each operation of `operations` into `count`, one for each name of the table
static void stick_counted(const StickOperations *operations, unsigned int *count)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = count, .bytes = s_names * EMBED_SIZEOF(unsigned int), .val = 0);
    for (unsigned int at = 0u; at < operations->count; at += 1u)
    {
        count[operations->operation[at].number] += 1u;
    }
}

// Each operation that `count` holds more of than `less`, `<name> <more>`, apart by ", ", in the order of their names,
// put on `line`. `less` is EMBED_NULL where the code takes none away
static void stick_counts_written(VerbaLinea *line, const unsigned int *count, const unsigned int *less)
{
    int first = 1;
    for (unsigned int operation = 0u; operation < s_names; operation += 1u)
    {
        const unsigned int taken = (less != EMBED_NULL) ? less[operation] : 0u;
        if (count[operation] > taken)
        {
            mmgr_line_put(line, first ? "" : ", ");
            mmgr_line_put(line, s_name[operation].text);
            mmgr_line_ch(line, ' ');
            mmgr_line_decimal(line, count[operation] - taken, 1u);
            first = 0;
        }
    }
}
