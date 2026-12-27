// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// lng_check_test.c: the test of src/lng/lng.c on tables whose defects and findings come from a read by hand.
//
//     utils/test/src/lng/lng_check_test.sh
//
// Each expectation below comes from a read of its input, and not from a run of the tool. Each check has a clean input
// it must pass and a broken one it must catch. A check that catches nothing looks the same as a check that cannot
// catch.
#include "../../../../includes/platform/platform.h"
#include "../../../../src/lng/lng.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

static unsigned int s_failures;

// the operator columns of the test's tables, in their order
static const char *const s_operators[6] = {"<", ">=", "+", "&", "&&", "-"};

// the lines of a table the test writes, each a record of a fixed bound, and the count of them
#define TEST_LINES 16u
#define TEST_LINE_BYTES 512u
static char s_line_bytes[TEST_LINES][TEST_LINE_BYTES];
static const char *s_line[TEST_LINES];
static unsigned int s_lines;
static VerbaLinea s_open;

// the texts a check reads back, each a record of a fixed bound
#define TEST_GOT 32u
static char s_got_bytes[TEST_GOT][TEST_LINE_BYTES];
static const char *s_got[TEST_GOT];

// the line of the next line of the table
static VerbaLinea *line_begun(void)
{
    if (s_lines >= TEST_LINES)
    {
        platform_process_ended(2);
    }
    s_open = mmgr_line_over(s_line_bytes[s_lines], TEST_LINE_BYTES);
    return &s_open;
}

// the line that line_begun began, ended and counted
static void line_ended(void)
{
    (void)mmgr_line_finish(&s_open);
    s_line[s_lines] = s_line_bytes[s_lines];
    s_lines += 1u;
}

// `text` as the next line of the table
static void line_add(const char *text)
{
    mmgr_line_put(line_begun(), text);
    line_ended();
}

// the `got_count` texts at `got` checked against the `count` texts at `wanted`, a failure printed under `label`
static void expect_texts(const char *label, const char *const *got, unsigned long long got_count,
                         const char *const *wanted, unsigned int count)
{
    int same = (got_count == count);
    for (unsigned int at = 0u; same && (at < count); at += 1u)
    {
        same = (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = got[at], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                           .other = wanted[at], .ci = EMBED_FALSE));
    }
    if (same)
    {
        return;
    }
    s_failures += 1u;
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "FAIL ");
    mmgr_line_put(output_line, label);
    mmgr_line_put(output_line, ": got");
    for (unsigned long long at = 0ULL; at < got_count; at += 1ULL)
    {
        mmgr_line_put(output_line, " [");
        mmgr_line_put(output_line, got[at]);
        mmgr_line_put(output_line, "]");
    }
    mmgr_line_put(output_line, ", wanted");
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        mmgr_line_put(output_line, " [");
        mmgr_line_put(output_line, wanted[at]);
        mmgr_line_put(output_line, "]");
    }
    mmgr_line_ch(output_line, '\n');
    platform_line_out_ended();
}

// the notes of `got` checked against the `count` texts at `wanted`, a failure printed under `label` where they differ
static void expect(const char *label, LngNotes *got, const char *const *wanted, unsigned int count)
{
    unsigned long long size = 0ULL;
    const char *const bytes = lng_notes_bytes(got, &size);
    unsigned int read = 0u;
    for (embed_word at = 0u; at < (embed_word)size;)
    {
        const char *const end = (const char *)EMBED_CALL(memor.chr, MemoriaCfg, .src = &bytes[at],
                                                         .bytes = (embed_word)size - at, .val = '\n');
        // each note ends at a line feed inside the text, at or above `at`
        const embed_word length = (end != EMBED_NULL) ? (embed_word)(end - &bytes[at]) : ((embed_word)size - at);
        if ((read >= TEST_GOT) || (length >= TEST_LINE_BYTES))
        {
            platform_process_ended(2);
        }
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_got_bytes[read], .src = &bytes[at], .bytes = length);
        s_got_bytes[read][length] = '\0';
        s_got[read] = s_got_bytes[read];
        read += 1u;
        at += length + 1u;
    }
    expect_texts(label, s_got, read, wanted, count);
}

// the `got_count` words at `got` checked against the `count` texts at `wanted`, a failure printed under `label`
static void expect_words(const char *label, const LngWord *got, unsigned long long got_count, const char *const *wanted,
                         unsigned int count)
{
    if (got_count > TEST_GOT)
    {
        platform_process_ended(2);
    }
    for (unsigned long long at = 0ULL; at < got_count; at += 1ULL)
    {
        s_got[at] = got[at].text;
    }
    expect_texts(label, s_got, got_count, wanted, count);
}

// the words and the places of `used` checked against `words` and `wheres`, `count` of each, under `label`
static void expect_uses(const char *label, const LngUses *used, const char *const *words, const char *const *wheres,
                        unsigned int count)
{
    if (used->count > TEST_GOT)
    {
        platform_process_ended(2);
    }
    for (unsigned long long at = 0ULL; at < used->count; at += 1ULL)
    {
        s_got[at] = used->use[at].word.text;
    }
    expect_texts(label, s_got, used->count, words, count);
    for (unsigned long long at = 0ULL; at < used->count; at += 1ULL)
    {
        s_got[at] = used->use[at].where;
    }
    expect_texts(label, s_got, used->count, wheres, count);
}

// `got` checked against `wanted`, a failure printed under `label` where they differ
static void expect_count(const char *label, unsigned int got, unsigned int wanted)
{
    if (got != wanted)
    {
        s_failures += 1u;
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "FAIL ");
            mmgr_line_put(output_line, label);
            mmgr_line_put(output_line, ": got ");
            mmgr_line_decimal(output_line, got, 1u);
            mmgr_line_put(output_line, ", wanted ");
            mmgr_line_decimal(output_line, wanted, 1u);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
}

// the six operator cells of a row, each "1" where `operators`, `count` of them, names its column, put on `line`
static void operator_cells(VerbaLinea *line, const char *const *operators, unsigned int count)
{
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        int marked = 0;
        for (unsigned int one = 0u; one < count; one += 1u)
        {
            marked =
                marked || (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_operators[at],
                                      .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = operators[one], .ci = EMBED_FALSE));
        }
        mmgr_line_put(line, (at == 0u) ? "" : "\t");
        mmgr_line_put(line, marked ? "1" : "");
    }
}

// a row of the transpiler's test table, its operator cells 1 for each of `operators`, `count` of them, apart by tabs
static void blank(const char *word, const char *type, const char *bits, const char *sign, const char *c_type,
                  const char *complement, const char *const *operators, unsigned int count)
{
    VerbaLinea *const line = line_begun();
    mmgr_line_put(line, word);
    mmgr_line_put(line, "\t");
    mmgr_line_put(line, type);
    mmgr_line_put(line, "\t\t\t\t\t\t");
    mmgr_line_put(line, bits);
    mmgr_line_put(line, "\t");
    mmgr_line_put(line, sign);
    mmgr_line_put(line, "\t");
    mmgr_line_put(line, c_type);
    mmgr_line_put(line, "\t");
    mmgr_line_put(line, complement);
    mmgr_line_put(line, "\t");
    operator_cells(line, operators, count);
    line_ended();
}

// the head of the transpiler's test table as the first line
static void head(void)
{
    line_add("word\ttype\tnames\tselected_by_process\tselected_by_step\tselected_by_branch\t"
             "selected_by_fulltrace\tbits\tsigned\tc_type\tcomplement\t<\t>=\t+\t&\t&&\t-");
}

// the lines read as a table into `table`, the defects of its form put into `defects`, and the lines let go
static void table_of(LngTable *table, LngNotes *defects)
{
    lng_table_free(table);
    lng_table_read(s_line, s_lines, table, defects);
    s_lines = 0u;
}

// the clean table: put after a head
static void clean(void)
{
    static const char *const s_below[1] = {"<"};
    static const char *const s_geq[1] = {">="};
    static const char *const s_add[1] = {"+"};
    static const char *const s_and[1] = {"&"};
    head();
    blank("below", "doing", "", "", "", "geq", s_below, 1u);
    blank("geq", "doing", "", "", "", "below", s_geq, 1u);
    blank("add", "doing", "", "", "", "", s_add, 1u);
    blank("and", "doing", "", "", "", "", s_and, 1u);
    blank("word", "thing", "32", "0", "unsigned int", "", EMBED_NULL, 0u);
}

// the head of a transpiler test table with a target column as the first line
static void target_head(void)
{
    line_add("word\ttype\tnames\ttarget\tselected_by_process\tselected_by_step\tselected_by_branch\t"
             "selected_by_fulltrace\tbits\tsigned\tc_type\tcomplement\t<\t>=\t+\t&\t&&\t-");
}

// a row of a transpiler test table with a target column, its operator cells 1 for each of `operators`, `count` of
// them
static void target_row(const char *word, const char *type, const char *target, const char *bits, const char *sign,
                       const char *const *operators, unsigned int count)
{
    VerbaLinea *const line = line_begun();
    mmgr_line_put(line, word);
    mmgr_line_put(line, "\t");
    mmgr_line_put(line, type);
    mmgr_line_put(line, "\t\t");
    mmgr_line_put(line, target);
    mmgr_line_put(line, "\t\t\t\t\t");
    mmgr_line_put(line, bits);
    mmgr_line_put(line, "\t");
    mmgr_line_put(line, sign);
    mmgr_line_put(line, "\t\t\t");
    operator_cells(line, operators, count);
    line_ended();
}

// the head of a language's test table as the first line
static void language_head(void)
{
    line_add("word\ttype\tnames\tprobe\texpected\twitness\tselected_by_process\tselected_by_step\t"
             "selected_by_branch\tselected_by_fulltrace\tbits\tsigned\ttranspiler\t<\t>=\t+\t&\t&&\t-");
}

// A row of a language's test table, its operator cells 1 for each of `operators`, `count` of them. A type's probe
// prints `expected`, and a type with no expected output has no probe. A relation's probe is a template, and its
// expected outputs are the ladder's
static void language_row(const char *word, const char *type, const char *expected, const char *witness,
                         const char *bits, const char *sign, const char *bridge, const char *const *operators,
                         unsigned int count)
{
    const int typed = (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = type, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                  .other = "type", .ci = EMBED_FALSE));
    const char *const probe = typed ? ((expected[0] != '\0') ? "probe" : "") : "answer = left + right;";
    VerbaLinea *const line = line_begun();
    mmgr_line_put(line, word);
    mmgr_line_put(line, "\t");
    mmgr_line_put(line, type);
    mmgr_line_put(line, "\t\t");
    mmgr_line_put(line, probe);
    mmgr_line_put(line, "\t");
    mmgr_line_put(line, typed ? expected : "");
    mmgr_line_put(line, "\t");
    mmgr_line_put(line, witness);
    mmgr_line_put(line, "\t\t\t\t\t");
    mmgr_line_put(line, bits);
    mmgr_line_put(line, "\t");
    mmgr_line_put(line, sign);
    mmgr_line_put(line, "\t");
    mmgr_line_put(line, bridge);
    mmgr_line_put(line, "\t");
    operator_cells(line, operators, count);
    line_ended();
}

// the bridge of the tests into `table`: add for + and sub for -, each with its ladder anchor, mul with none, and
// word, a thing of 32 bits
static void bridge_of(LngTable *table, LngNotes *defects)
{
    line_add("word\ttype\tnames\ttarget\tanchor\tselected_by_process\tselected_by_step\tselected_by_branch\t"
             "selected_by_fulltrace\tbits\tsigned\tc_type\tcomplement\t<\t>=\t+\t&\t&&\t-");
    line_add("add\tdoing\t\t\tadd\t\t\t\t\t\t\t\t\t\t\t1\t\t\t");
    line_add("sub\tdoing\t\t\ttake\t\t\t\t\t\t\t\t\t\t\t\t\t\t1");
    line_add("mul\tdoing\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t");
    line_add("word\tthing\t\t\t\t\t\t\t\t32\t0\t\t\t\t\t\t\t\t");
    table_of(table, defects);
}

// a row of a high order test table, its cells apart by tabs
static void hol_row(const char *word, const char *type, const char *bits, const char *sign, const char *crossed,
                    const char *below, const char *plus)
{
    VerbaLinea *const line = line_begun();
    mmgr_line_put(line, word);
    mmgr_line_put(line, "\t");
    mmgr_line_put(line, type);
    mmgr_line_put(line, "\t\t\t\t\t\t");
    mmgr_line_put(line, bits);
    mmgr_line_put(line, "\t");
    mmgr_line_put(line, sign);
    mmgr_line_put(line, "\t");
    mmgr_line_put(line, crossed);
    mmgr_line_put(line, "\t");
    mmgr_line_put(line, below);
    mmgr_line_put(line, "\t");
    mmgr_line_put(line, plus);
    line_ended();
}

// the head of a high order test table as the first line
static void hol_head(void)
{
    line_add("word\ttype\tnames\tselected_by_process\tselected_by_step\tselected_by_branch\t"
             "selected_by_fulltrace\tbits\tsigned\ttranspiler\t<\t+");
}

// the head of a matrix test table as the first line, with the arrow column where `arrowed`
static void asm_head(int arrowed)
{
    VerbaLinea *const line = line_begun();
    mmgr_line_put(line,
                  "mnemonic\ttable\tpast\tpresent\tpast left\tpast right\tpresent left\tpresent right\tleft\tright");
    mmgr_line_put(line, arrowed ? "\tarrow" : "");
    line_ended();
}

// a row of a matrix test table, its `count` cells apart by tabs
static void asm_row(const char *const *cells, unsigned int count)
{
    VerbaLinea *const line = line_begun();
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        mmgr_line_put(line, (at == 0u) ? "" : "\t");
        mmgr_line_put(line, cells[at]);
    }
    line_ended();
}

// the use of `word` at `where` written into `use`
static void use_set(LngUse *use, const char *word, const char *where)
{
    lng_word_set(&use->word, word, EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = word, .cap = LNG_WORD_BYTES));
    VerbaLinea where_line = mmgr_line_over(use->where, EMBED_SIZEOF(use->where));
    mmgr_line_put(&where_line, where);
    (void)mmgr_line_finish(&where_line);
}

int program_main(int argc, char **argv)
{
    LngNotes defects = {0};
    LngNotes findings = {0};
    LngTable table = {0};

    clean();
    table_of(&table, &defects);
    expect_count("a clean table reads whole", table.rows, 5u);
    expect("a clean table reads whole", &defects, EMBED_NULL, 0u);
    lng_table_check(&table, LNG_TRANSPILER, &defects);
    expect("a clean table has no defect", &defects, EMBED_NULL, 0u);
    lng_table_findings(&table, &findings);
    expect("a clean table has no finding", &findings, EMBED_NULL, 0u);

    clean();
    line_add("short\tthing");
    table_of(&table, &defects);
    static const char *const s_short[1] = {"line 7 has 2 cells where the head has 17"};
    expect("a short row is a defect", &defects, s_short, 1u);
    lng_notes_ended(&defects);

    {
        static const char *const s_below[1] = {"<"};
        static const char *const s_geq[1] = {">="};
        static const char *const s_add[1] = {"+"};
        head();
        blank("below", "doing", "", "", "", "geq", s_below, 1u);
        blank("geq", "doing", "", "", "", "add", s_geq, 1u);
        blank("add", "doing", "", "", "", "", s_add, 1u);
        blank("add", "doing", "", "", "", "", s_add, 1u);
        blank("word", "noun", "", "", "", "", EMBED_NULL, 0u);
        table_of(&table, &defects);
        lng_table_check(&table, LNG_TRANSPILER, &defects);
        static const char *const s_wanted[4] = {
            "add doing is listed twice",
            "word has the type noun, which no table names",
            "below complements geq, which does not complement it back",
            "geq complements add, which does not complement it back",
        };
        expect("each defect of a broken table", &defects, s_wanted, 4u);
        lng_notes_ended(&defects);
    }

    {
        static const char *const s_below[1] = {"<"};
        static const char *const s_plus[1] = {"+"};
        head();
        blank("below", "doing", "", "", "", "geq", s_below, 1u);
        blank("geq", "doing", "", "", "", "below", s_plus, 1u);
        table_of(&table, &defects);
        lng_table_check(&table, LNG_TRANSPILER, &defects);
        static const char *const s_wanted[2] = {
            "below complements geq, and + does not negate <",
            "geq complements below, and < does not negate +",
        };
        expect("a complement that does not negate", &defects, s_wanted, 2u);
        lng_notes_ended(&defects);
    }

    {
        static const char *const s_minus[1] = {"-"};
        static const char *const s_and[1] = {"&"};
        static const char *const s_both[1] = {"&&"};
        head();
        blank("subtract", "doing", "", "", "", "", s_minus, 1u);
        blank("borrow", "doing", "", "", "", "", s_minus, 1u);
        blank("and", "doing", "", "", "", "", s_and, 1u);
        blank("and", "gluing", "", "", "", "", s_both, 1u);
        table_of(&table, &defects);
        lng_table_findings(&table, &findings);
        static const char *const s_wanted[2] = {
            "subtract, borrow are doing words that all mean -",
            "and is doing meaning & and gluing meaning &&",
        };
        expect("synonyms and a homonym", &findings, s_wanted, 2u);
        lng_notes_ended(&findings);
    }

    {
        LngFew words;
        words.count = 0u;
        lng_words_of("test_signed_word_below_and", &words);
        static const char *const s_compound[5] = {"test", "signed", "word", "below", "and"};
        expect_words("words of a compound", words.word, words.count, s_compound, 5u);
        words.count = 0u;
        lng_words_of("probe_sm_86", &words);
        static const char *const s_numbered[2] = {"probe", "sm"};
        expect_words("words skip numbers", words.word, words.count, s_numbered, 2u);
    }

    {
        LngFew operators;
        lng_c_operators("    {to} = ({left} != 0u) && ({right} << 3u) + {also}[2];\\n", &operators);
        static const char *const s_written[4] = {"!=", "&&", "+", "<<"};
        expect_words("operators of a C text", operators.word, operators.count, s_written, 4u);
        lng_c_operators("    {to} -= {left} & 0xffu;\\n", &operators);
        static const char *const s_compound[2] = {"&", "-"};
        expect_words("a compound assignment is its operator", operators.word, operators.count, s_compound, 2u);
        lng_c_operators("// a + b\\n", &operators);
        expect_words("a note writes nothing", operators.word, operators.count, EMBED_NULL, 0u);
    }

    {
        clean();
        table_of(&table, &defects);
        LngWord name;
        lng_word_set(&name, "word_add", 8u);
        const char *texts[1] = {"    {to} = {left} + {right};\\n"};
        lng_form_findings(&table, &name, texts, 1ULL, &findings);
        expect("a form whose name matches its text", &findings, EMBED_NULL, 0u);
        texts[0] = "    {to} = {left} & {right};\\n";
        lng_form_findings(&table, &name, texts, 1ULL, &findings);
        static const char *const s_wanted[2] = {
            "word_add claims + through add, and its form writes none of it",
            "word_add writes &, which no word of its name claims",
        };
        expect("a form whose name and text disagree", &findings, s_wanted, 2u);
        lng_notes_ended(&findings);
    }

    LngTable hol = {0};
    {
        static const char *const s_add[1] = {"+"};
        head();
        blank("word", "thing", "32", "0", "unsigned int", "", EMBED_NULL, 0u);
        blank("add", "doing", "", "", "", "", s_add, 1u);
        table_of(&table, &defects);
        hol_head();
        hol_row("u32_t", "type", "32", "0", "word", "", "");
        hol_row("plus", "plain", "", "", "add", "", "1");
        table_of(&hol, &defects);
        lng_hol_check(&table, &hol, &defects, &findings);
        expect("a cross that agrees", &defects, EMBED_NULL, 0u);
        expect("a cross that agrees", &findings, EMBED_NULL, 0u);

        hol_head();
        hol_row("i32_t", "type", "32", "1", "word", "", "");
        hol_row("u16_t", "type", "16", "0", "halfword", "", "");
        table_of(&hol, &defects);
        lng_hol_check(&table, &hol, &defects, &findings);
        static const char *const s_crossed[2] = {
            "i32_t is 32 bits signed 1 and crosses to word, which is 32 bits signed 0",
            "u16_t crosses to halfword, which the transpiler has no word for",
        };
        static const char *const s_gaps[2] = {
            "the transpiler's word is 32 bits signed 0, and no high order type is",
            "the high order language has no word for +, which the transpiler means by add",
        };
        expect("a cross that disagrees and a gap", &defects, s_crossed, 2u);
        expect("a cross that disagrees and a gap", &findings, s_gaps, 2u);
        lng_notes_ended(&defects);
        lng_notes_ended(&findings);
    }

    {
        static const char *const s_add[1] = {"+"};
        static const char *const s_below[1] = {"<"};
        hol_head();
        hol_row("add", "core op", "", "", "", "", "1");
        hol_row("lt", "core op", "", "", "", "1", "");
        hol_row("u32_t", "type", "32", "0", "word", "", "");
        table_of(&hol, &defects);
        head();
        blank("word", "thing", "32", "0", "unsigned int", "", EMBED_NULL, 0u);
        blank("add", "doing", "", "", "", "", s_add, 1u);
        blank("below", "doing", "", "", "", "", s_below, 1u);
        table_of(&table, &defects);
        lng_hol_check(&table, &hol, &defects, &findings);
        static const char *const s_wanted[1] = {"the transpiler names < below where the core op is lt"};
        expect("a doing word named apart from its core op", &defects, EMBED_NULL, 0u);
        expect("a doing word named apart from its core op", &findings, s_wanted, 1u);
        lng_notes_ended(&findings);
    }

    static const char s_matrix[] = "the state-transition matrix";
    LngTable matrix = {0};
    {
        static const char *const s_core[10] = {"core", s_matrix, "lead", "lead", "1", "0", "1", "0", "=", "="};
        static const char *const s_rite[10] = {"core", s_matrix, "rite", "rite", "0", "1", "0", "1", "=", "="};
        asm_head(0);
        asm_row(s_core, 10u);
        asm_row(s_rite, 10u);
        table_of(&matrix, &defects);
        lng_asm_check(&matrix, &defects, &findings);
        expect("a matrix with nothing to find", &defects, EMBED_NULL, 0u);
        expect("a matrix with nothing to find", &findings, EMBED_NULL, 0u);
    }

    {
        static const char *const s_rows[6][10] = {
            {"core", s_matrix, "lead", "lead", "1", "0", "1", "0", "=", "="},
            {"surv", s_matrix, "rite", "rite", "0", "1", "0", "1", "=", "="},
            {"drop", s_matrix, "dual", "lead", "1", "1", "1", "0", "=", "0"},
            {"drop", s_matrix, "dual", "void", "1", "1", "0", "0", "0", "0"},
            {"halt", s_matrix, "dual", "void", "1", "1", "0", "0", "0", "0"},
            {"wait", s_matrix, "busy", "wait", "-", "-", "-", "-", "-", "-"},
        };
        asm_head(0);
        for (unsigned int row = 0u; row < 6u; row += 1u)
        {
            asm_row(s_rows[row], 10u);
        }
        table_of(&matrix, &defects);
        lng_asm_check(&matrix, &defects, &findings);
        static const char *const s_wanted_defects[1] = {
            "the state-transition matrix names dual to void both drop and halt"};
        static const char *const s_wanted_findings[3] = {
            "wait is a state and also the mnemonic of busy to wait in the state-transition matrix",
            "drop does left 0 right 0, left = right 0 to the pair",
            "the state-transition matrix names lead to lead core and its mirror rite to rite surv",
        };
        expect("each thing a matrix gets wrong", &defects, s_wanted_defects, 1u);
        expect("each thing a matrix gets wrong", &findings, s_wanted_findings, 3u);
        lng_notes_ended(&defects);
        lng_notes_ended(&findings);
    }

    {
        static const char *const s_rows[4][11] = {
            {"pass", s_matrix, "lead", "rite", "1", "0", "0", "1", "0", "1", "x>"},
            {"drop", s_matrix, "lead", "void", "1", "0", "0", "0", "0", "=", "->"},
            {"sync", s_matrix, "busy", "dual", "-", "-", "1", "1", "-", "-", "*>"},
            {"core", "the branch pair", "lead", "void", "1", "0", "0", "0", "-", "-", ""},
        };
        asm_head(1);
        for (unsigned int row = 0u; row < 4u; row += 1u)
        {
            asm_row(s_rows[row], 11u);
        }
        table_of(&matrix, &defects);
        lng_asm_check(&matrix, &defects, &findings);
        expect("each arrow its bits give", &defects, EMBED_NULL, 0u);
        expect("each arrow its bits give", &findings, EMBED_NULL, 0u);

        // the transpiler forms: a side that keeps its bit is copy, and one that reaches the other bit is invert
        LngTable words = {0};
        line_add("word\ttype\ttarget\tanchor");
        line_add("set\tdoing\t\tcopy");
        line_add("not\tdoing\t\tinvert");
        table_of(&words, &defects);
        const char *left = EMBED_NULL;
        const char *right = EMBED_NULL;
        static char s_formed[4][64];
        const char *formed_texts[4];
        for (unsigned int row = 0u; row < 4u; row += 1u)
        {
            const int formed = lng_asm_form(&words, &matrix, row, &left, &right);
            VerbaLinea formed_line = mmgr_line_over(s_formed[row], EMBED_SIZEOF(s_formed[row]));
            mmgr_line_put(&formed_line, s_rows[row][0]);
            mmgr_line_put(&formed_line, " ");
            mmgr_line_put(&formed_line, formed ? left : "-");
            mmgr_line_put(&formed_line, " ");
            mmgr_line_put(&formed_line, formed ? right : "-");
            (void)mmgr_line_finish(&formed_line);
            formed_texts[row] = s_formed[row];
        }
        static const char *const s_forms[4] = {"pass not not", "drop not set", "sync - -", "core - -"};
        expect_texts("each transition's transpiler form", formed_texts, 4u, s_forms, 4u);
        const unsigned int formed = lng_asm_forms(&words, &matrix, &defects, &findings);
        static const char *const s_holes[2] = {
            "core has no transpiler form: no transition of it gives each side a bit",
            "sync has no transpiler form: no transition of it gives each side a bit",
        };
        expect_count("the mnemonics with a transpiler form", formed, 2u);
        expect("the mnemonics with a transpiler form", &defects, EMBED_NULL, 0u);
        expect("the mnemonics with no transpiler form", &findings, s_holes, 2u);
        lng_notes_ended(&findings);

        // with no word for invert, each side that reaches the other bit is a defect
        line_add("word\ttype\ttarget\tanchor");
        line_add("set\tdoing\t\tcopy");
        table_of(&words, &defects);
        lng_asm_forms(&words, &matrix, &defects, &findings);
        static const char *const s_unanchored[3] = {
            "lead to rite in the state-transition matrix takes the anchor invert, and no one transpiler word has it",
            "lead to rite in the state-transition matrix takes the anchor invert, and no one transpiler word has it",
            "lead to void in the state-transition matrix takes the anchor invert, and no one transpiler word has it",
        };
        expect("a side anchor no transpiler word has", &defects, s_unanchored, 3u);
        lng_notes_ended(&defects);
        lng_notes_ended(&findings);
        lng_table_free(&words);

        // the .g operators: + through its core op add to the anchor add, and < through lt, whose transpiler word has
        // no anchor
        LngTable hol_words = {0};
        hol_head();
        hol_row("u32_t", "type", "32", "0", "word", "", "");
        hol_row("add", "core op", "", "", "", "", "1");
        hol_row("lt", "core op", "", "", "", "1", "");
        table_of(&hol_words, &defects);
        line_add("word\ttype\ttarget\tanchor");
        line_add("add\tdoing\t\tadd");
        line_add("lt\tdoing\t\t");
        table_of(&words, &defects);
        const char *word = EMBED_NULL;
        static char s_read[2][64];
        const char *read_texts[2];
        const char *const plus = lng_g_anchor(&hol_words, &words, "+", &word);
        VerbaLinea plus_line = mmgr_line_over(s_read[0], EMBED_SIZEOF(s_read[0]));
        mmgr_line_put(&plus_line, (word != EMBED_NULL) ? word : "-");
        mmgr_line_put(&plus_line, " ");
        mmgr_line_put(&plus_line, (plus != EMBED_NULL) ? plus : "-");
        (void)mmgr_line_finish(&plus_line);
        const char *const below = lng_g_anchor(&hol_words, &words, "<", &word);
        VerbaLinea below_line = mmgr_line_over(s_read[1], EMBED_SIZEOF(s_read[1]));
        mmgr_line_put(&below_line, (word != EMBED_NULL) ? word : "-");
        mmgr_line_put(&below_line, " ");
        mmgr_line_put(&below_line, (below != EMBED_NULL) ? below : "-");
        (void)mmgr_line_finish(&below_line);
        read_texts[0] = s_read[0];
        read_texts[1] = s_read[1];
        static const char *const s_read_wanted[2] = {"add add", "lt -"};
        expect_texts("a .g operator compiled to its anchor", read_texts, 2u, s_read_wanted, 2u);
        const unsigned int compiled = lng_g_bindings(&hol_words, &words, &findings);
        static const char *const s_unbound[1] = {"the .g operator < reads lt, which has no gsm cases"};
        expect_count("the .g operators with gsm", compiled, 1u);
        expect("a .g operator with no gsm", &findings, s_unbound, 1u);
        lng_notes_ended(&defects);
        lng_notes_ended(&findings);
        lng_table_free(&words);
        lng_table_free(&hol_words);
    }

    {
        static const char *const s_rows[3][11] = {
            {"pass", s_matrix, "lead", "rite", "1", "0", "0", "1", "0", "1", "->"},
            {"drop", s_matrix, "lead", "void", "1", "0", "0", "0", "0", "=", "x>"},
            {"core", "the branch pair", "lead", "void", "1", "0", "0", "0", "-", "-", "*>"},
        };
        asm_head(1);
        for (unsigned int row = 0u; row < 3u; row += 1u)
        {
            asm_row(s_rows[row], 11u);
        }
        table_of(&matrix, &defects);
        lng_asm_check(&matrix, &defects, &findings);
        static const char *const s_wanted[3] = {
            "lead to rite in the state-transition matrix is written -> and its bits give x>",
            "lead to void in the state-transition matrix is written x> and its bits give ->",
            "lead to void in the branch pair is written *> and its bits give none",
        };
        expect("arrows their bits do not give", &defects, s_wanted, 3u);
        lng_notes_ended(&defects);
        lng_notes_ended(&findings);
    }

    {
        // a .ksc with lines of its own, a who line and a block of the ruleset's language. The ksc reads its own lines
        // and the ruleset reads the lines of the block. Each line keeps its number. The test has no run. The lines
        // come from a file, as those of lng_check do
        static KfileLines s_file;
        static const char s_lines[] = "channel probe_sm\n"
                                      "who 00000000000000000000000000000000\n"
                                      "__krs__(\n"
                                      "form word_add w = {to} = {left} + {right};\n"
                                      "bank wide 8\n"
                                      ")__krs__\n"
                                      "count probe_sm three 3\n";
        const int read = (argc == 2) && platform_file_written(argv[1], s_lines, EMBED_SIZEOF(s_lines) - 1u) &&
                         kfile_lines_read(&s_file, argv[1]);
        expect_count("the lines of the ksc read from its file", read ? s_file.lines : 0u, 7u);
        LngUses used = {EMBED_NULL, 0ULL, 0ULL};
        lng_ksc_words("x.ksc", &s_file, &used);
        static const char *const s_ksc_words[5] = {"channel", "count", "probe", "sm", "three"};
        static const char *const s_ksc_where[5] = {"x.ksc:1", "x.ksc:7", "x.ksc:1", "x.ksc:1", "x.ksc:7"};
        expect_uses("the ksc reads its own lines", &used, s_ksc_words, s_ksc_where, 5u);
        lng_uses_ended(&used);
        LngLines found_lines = {EMBED_NULL, EMBED_NULL, 0u};
        lng_ruleset_lines(&s_file, &found_lines);
        static const char *const s_lines_expected[7] = {
            "", "", "", "form word_add w = {to} = {left} + {right};", "bank wide 8", "", ""};
        expect_texts("the ruleset reads the block's lines", found_lines.line, found_lines.count, s_lines_expected, 7u);
        lng_ruleset_words("x.ksc", found_lines.line, found_lines.count, &used);
        static const char *const s_ruleset_words[6] = {"add", "bank", "form", "w", "wide", "word"};
        static const char *const s_ruleset_where[6] = {"x.ksc:4", "x.ksc:5", "x.ksc:4",
                                                       "x.ksc:4", "x.ksc:5", "x.ksc:4"};
        expect_uses("the ruleset reads the block's lines", &used, s_ruleset_words, s_ruleset_where, 6u);
        lng_uses_ended(&used);
        lng_lines_ended(&found_lines);
        kfile_lines_free(&s_file);
    }

    {
        // the target of a file is its name without its folders and its extension
        char target[16];
        const char *got[1] = {target};
        lng_target_of("src/table/openqasm2_0.krs", target, EMBED_SIZEOF(target));
        static const char *const s_qasm[1] = {"openqasm2_0"};
        expect_texts("the target of a path", got, 1u, s_qasm, 1u);
        lng_target_of("table\\sm_86.ksc", target, EMBED_SIZEOF(target));
        static const char *const s_part[1] = {"sm_86"};
        expect_texts("the target of a path with back slashes", got, 1u, s_part, 1u);
        lng_target_of("openqasm2_0.krs", target, 4u);
        static const char *const s_cut[1] = {"ope"};
        expect_texts("the target cut to its capacity", got, 1u, s_cut, 1u);
    }

    {
        // a word of no target is a word for every file, and a target's word is a word only for a file of that target
        static const char *const s_add[1] = {"+"};
        target_head();
        target_row("add", "doing", "", "", "", s_add, 1u);
        target_row("gate", "doing", "qasm", "", "", EMBED_NULL, 0u);
        target_row("t", "doing", "qasm", "", "", EMBED_NULL, 0u);
        target_row("t", "thing", "qasm", "", "", EMBED_NULL, 0u);
        table_of(&table, &defects);
        expect("a table with targets reads whole", &defects, EMBED_NULL, 0u);
        lng_table_check(&table, LNG_TRANSPILER, &defects);
        expect("one word of two types in a target is no defect", &defects, EMBED_NULL, 0u);
        static LngUse s_uses[4];
        use_set(&s_uses[0], "add", "x:1");
        use_set(&s_uses[1], "gate", "x:2");
        use_set(&s_uses[2], "nand", "x:3");
        use_set(&s_uses[3], "t", "x:4");
        const LngUses used = {s_uses, 4ULL, 4ULL};
        lng_used_check(&table, "table/qasm.krs", &used, &defects);
        static const char *const s_own[1] = {"nand is used at x:3 and no table contains it"};
        expect("a file of the target reads its target's words", &defects, s_own, 1u);
        lng_notes_ended(&defects);
        lng_used_check(&table, "table/c.krs", &used, &defects);
        static const char *const s_other[3] = {
            "gate is used at x:2 and no table contains it",
            "nand is used at x:3 and no table contains it",
            "t is used at x:4 and no table contains it",
        };
        expect("a file of another target does not read them", &defects, s_other, 3u);
        lng_notes_ended(&defects);
        lng_table_findings(&table, &findings);
        static const char *const s_two[1] = {"t of qasm is doing meaning no operator and thing meaning no operator"};
        expect("one word of two types in a target", &findings, s_two, 1u);
        lng_notes_ended(&findings);
    }

    {
        // a target's word and the transpiler's word of the same letters are two words
        static const char *const s_add[1] = {"+"};
        target_head();
        target_row("t", "thing", "", "", "", EMBED_NULL, 0u);
        target_row("t", "doing", "qasm", "", "", EMBED_NULL, 0u);
        target_row("add", "doing", "", "", "", s_add, 1u);
        target_row("add", "doing", "qasm", "", "", EMBED_NULL, 0u);
        table_of(&table, &defects);
        lng_table_check(&table, LNG_TRANSPILER, &defects);
        expect("a word in two targets is no defect", &defects, EMBED_NULL, 0u);
        lng_table_findings(&table, &findings);
        expect("a word in two targets has one meaning in each", &findings, EMBED_NULL, 0u);
        lng_notes_ended(&findings);

        target_head();
        target_row("add", "doing", "", "", "", s_add, 1u);
        target_row("add", "doing", "qasm", "", "", EMBED_NULL, 0u);
        target_row("add", "doing", "qasm", "", "", EMBED_NULL, 0u);
        table_of(&table, &defects);
        lng_table_check(&table, LNG_TRANSPILER, &defects);
        static const char *const s_twice[1] = {"add doing of qasm is listed twice"};
        expect("a row listed twice in one target", &defects, s_twice, 1u);
        lng_notes_ended(&defects);
    }

    {
        // the cross reads the transpiler's own things, and no target's thing
        static const char *const s_add[1] = {"+"};
        target_head();
        target_row("word", "thing", "", "32", "0", EMBED_NULL, 0u);
        target_row("add", "doing", "", "", "", s_add, 1u);
        target_row("pi", "thing", "qasm", "", "", EMBED_NULL, 0u);
        table_of(&table, &defects);
        hol_head();
        hol_row("u32_t", "type", "32", "0", "word", "", "");
        hol_row("plus", "plain", "", "", "add", "", "1");
        hol_row("angle", "type", "64", "1", "pi", "", "");
        table_of(&hol, &defects);
        lng_hol_check(&table, &hol, &defects, &findings);
        static const char *const s_crossed[1] = {"angle crosses to pi, which the transpiler has no word for"};
        expect("a cross into a target's thing", &defects, s_crossed, 1u);
        expect("a cross into a target's thing", &findings, EMBED_NULL, 0u);
        lng_notes_ended(&defects);
        lng_notes_ended(&findings);
    }

    {
        // a language's table whose rows each bridge to a transpiler word, every row witnessed
        static const char *const s_add[1] = {"+"};
        LngTable bridge = {0};
        bridge_of(&bridge, &defects);
        language_head();
        language_row("+", "core op", "", "cc", "", "", "add", s_add, 1u);
        language_row("uint32_t", "type", "32 0", "cc", "32", "0", "word", EMBED_NULL, 0u);
        table_of(&table, &defects);
        lng_target_check(&bridge, &table, "c", &defects, &findings);
        expect("a clean language table", &defects, EMBED_NULL, 0u);
        expect("a clean language table", &findings, EMBED_NULL, 0u);
        lng_table_free(&bridge);
    }

    {
        // each defect of a language's table, and a row with no witness
        static const char *const s_add[1] = {"+"};
        static const char *const s_minus[1] = {"-"};
        LngTable bridge = {0};
        bridge_of(&bridge, &defects);
        language_head();
        language_row("+", "verb", "", "cc", "", "", "add", s_add, 1u);
        language_row("*", "core op", "", "cc", "", "", "mul", EMBED_NULL, 0u);
        language_row("-", "core op", "", "", "", "", "add", s_minus, 1u);
        language_row("uint16_t", "type", "16 0", "", "16", "0", "word", EMBED_NULL, 0u);
        language_row("+=", "core op", "", "", "", "", "", EMBED_NULL, 0u);
        table_of(&table, &defects);
        lng_target_check(&bridge, &table, "c", &defects, &findings);
        static const char *const s_defects[5] = {
            "c's + has the type verb, which no table names",
            "c bridges to add twice",
            "c's - marks -, and its bridge add does not",
            "c's uint16_t is 16 bits signed 0 and bridges to word, which is 32 bits signed 0",
            "c's += bridges to no transpiler word, and no lift takes it to gsm",
        };
        static const char *const s_holes[3] = {
            "c's * bridges to mul, which has no gsm cases, and no lift goes through it",
            "c's - for add has no witness, and no lift goes through it",
            "c's uint16_t for word has no witness, and no lift goes through it",
        };
        expect("each defect of a language table", &defects, s_defects, 5u);
        expect("each hole of a language table", &findings, s_holes, 3u);
        lng_notes_ended(&defects);
        lng_notes_ended(&findings);
        lng_table_free(&bridge);
    }

    {
        // the holes between two languages, and a lift through the bridge
        static const char *const s_add[1] = {"+"};
        static const char *const s_minus[1] = {"-"};
        LngTable bridge = {0};
        LngTable c = {0};
        LngTable py = {0};
        bridge_of(&bridge, &defects);
        language_head();
        language_row("+", "core op", "", "cc", "", "", "add", s_add, 1u);
        language_row("-", "core op", "", "cc", "", "", "sub", s_minus, 1u);
        language_row("*", "core op", "", "", "", "", "mul", EMBED_NULL, 0u);
        language_row("uint32_t", "type", "32 0", "cc", "32", "0", "word", EMBED_NULL, 0u);
        table_of(&c, &defects);
        language_head();
        language_row("+", "core op", "", "python", "", "", "add", s_add, 1u);
        language_row("uint32_t", "type", "32 1", "python", "32", "0", "word", EMBED_NULL, 0u);
        table_of(&py, &defects);
        const LngTable *const s_tables[2] = {&c, &py};
        static const char *const s_names[2] = {"c", "py"};
        lng_targets_holes(s_tables, s_names, 2u, &defects, &findings);
        static const char *const s_disagree[1] = {"c expects 32 0 for word, and py expects 32 1"};
        static const char *const s_missing[2] = {"py has no row for mul, which c bridges to",
                                                 "py has no row for sub, which c bridges to"};
        expect("two languages that disagree", &defects, s_disagree, 1u);
        expect("a bridge word one language lacks", &findings, s_missing, 2u);
        lng_notes_ended(&defects);
        lng_notes_ended(&findings);

        LngNotes refusals = {0};
        const char *const lifted = lng_lift(&bridge, &c, "c", &py, "py", "add", &refusals);
        const char *const got[1] = {(lifted != EMBED_NULL) ? lifted : "(refused)"};
        static const char *const s_lifted[1] = {"+"};
        expect_texts("a lift of add from c to py", got, 1u, s_lifted, 1u);
        expect("a lift of add from c to py", &refusals, EMBED_NULL, 0u);
        static const char *const s_refused[4] = {
            "py has no row for sub",
            "mul has no gsm cases, and no lift goes through it",
            "the transpiler has no word div, and no lift goes through it",
            "the transpiler has no word ad, and no lift goes through it",
        };
        const char *const no_row = lng_lift(&bridge, &c, "c", &py, "py", "sub", &refusals);
        const char *const no_gsm = lng_lift(&bridge, &c, "c", &py, "py", "mul", &refusals);
        const char *const no_word = lng_lift(&bridge, &c, "c", &py, "py", "div", &refusals);
        // a typo of add halts the lift, as every word outside the tables does
        const char *const typo = lng_lift(&bridge, &c, "c", &py, "py", "ad", &refusals);
        expect("each lift that refuses", &refusals, s_refused, 4u);
        expect_count(
            "each lift that refuses",
            (no_row == EMBED_NULL) && (no_gsm == EMBED_NULL) && (no_word == EMBED_NULL) && (typo == EMBED_NULL), 1u);
        lng_notes_ended(&refusals);

        language_head();
        language_row("+", "core op", "", "", "", "", "add", s_add, 1u);
        table_of(&py, &defects);
        const char *const unwitnessed = lng_lift(&bridge, &c, "c", &py, "py", "add", &refusals);
        static const char *const s_hole[1] = {"py's + for add has no witness"};
        expect("a lift into a hole", &refusals, s_hole, 1u);
        expect_count("a lift into a hole", unwitnessed == EMBED_NULL, 1u);
        lng_notes_ended(&refusals);

        // the proofs: the theorem names of a Lean file, one in guillemets, and a def that is no theorem
        static const char *const s_lean[4] = {
            "theorem add (a b : Word) : True := trivial",
            "theorem \xc2\xab"
            "not"
            "\xc2\xbb (a : Word) : True := trivial",
            "def sub := 0",
            "  theorem inner : True := trivial",
        };
        LngWords theorems = {EMBED_NULL, 0ULL};
        lng_theorem_names(s_lean, 4u, &theorems);
        static const char *const s_named[2] = {"add", "not"};
        expect_words("the theorems of a Lean file", theorems.word, theorems.count, s_named, 2u);
        // a witnessed relation with a theorem, one with none, a type and a hole: only the second is a finding
        language_head();
        language_row("+", "core op", "", "python", "", "", "add", s_add, 1u);
        language_row("-", "core op", "", "python", "", "", "sub", EMBED_NULL, 0u);
        language_row("uint32_t", "type", "32 0", "python", "32", "0", "word", EMBED_NULL, 0u);
        language_row("*", "core op", "", "", "", "", "mul", EMBED_NULL, 0u);
        table_of(&py, &defects);
        lng_target_proofs(&py, "py", "Lng/py_lng.lean", &theorems, &findings);
        static const char *const s_unproven[1] = {"py's - for sub has no proof in Lng/py_lng.lean"};
        expect("a witnessed relation with no theorem", &findings, s_unproven, 1u);
        lng_notes_ended(&findings);
        lng_target_proofs(&py, "py", "Lng/py_lng.lean", EMBED_NULL, &findings);
        static const char *const s_no_file[1] = {"py has no proof file, Lng/py_lng.lean"};
        expect("a target with no Lean file", &findings, s_no_file, 1u);
        lng_notes_ended(&findings);
        lng_words_ended(&theorems);
        lng_notes_ended(&defects);
        lng_table_free(&py);
        lng_table_free(&c);
        lng_table_free(&bridge);
    }

    lng_table_free(&matrix);
    lng_table_free(&hol);
    lng_table_free(&table);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_decimal(output_line, s_failures, 1u);
        mmgr_line_put(output_line, " failures");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return (s_failures != 0u) ? 1 : 0;
}
