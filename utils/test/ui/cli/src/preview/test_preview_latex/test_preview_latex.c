// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_preview_latex.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/preview/preview_latex.c
//
// A LaTeX text sets out as items sorted by their blocks' tops. The cases show a heading with its number, and a
// paragraph that justifies each line but its last. They show a display with its number that a reference reads, a
// fraction's rule, a list's labels and a table's rules. Then a macro of the text that expands, and a command that
// the layout does not know, which shows in the signal
#include "includes/graphics/font/font_families.h"
#include "includes/platform/platform.h"
#include "includes/text/utf8/utf8.h"
#include "ui/cli/src/preview/latex_faces.h"
#include "ui/cli/src/preview/preview.h"
#include "ui/cli/src/preview/preview_latex.h"
#include "ui/cli/src/preview/preview_markdown.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"
#include "verba_scribo/verba_linea.h"

// Whether this machine has Linux Libertine, the first serif of the plugin. The widths of a space and of a comma, and
// the depth of a line, are those of the serif that the text takes. A case that measures them measures this serif
static int serif_measured(void)
{
    static const char *const s_serif[1][4] = {{"LinLibertine_R_G.ttf", "", "", ""}};
    static char s_faces[4][PATH_MAX_LEN];
    EMBED_CALL(font_families.find, FontFamiliesCfg, .families = s_serif, .count = 1u, .paths = s_faces);
    return s_faces[0][0] != '\0';
}

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

// the item `at` of `items`, read out of its cell
static CliPreviewItem item_of(const CliPreviewItems *items, unsigned int at)
{
    CliPreviewItem item = {0};
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = items->cell, .offset = CLI_PREVIEW_ITEM_AT(at), .dst = &item, .bytes = EMBED_SIZEOF(item)});
    return item;
}

// the block `at` of `items`, read out of its cell
static CliPreviewBlock block_of(const CliPreviewItems *items, unsigned int at)
{
    CliPreviewBlock block = {0};
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = items->cell, .offset = CLI_PREVIEW_BLOCK_AT(items, at), .dst = &block, .bytes = EMBED_SIZEOF(block)});
    return block;
}

// whether the `length` bytes at `at` of the text of `items` read `text`
static int text_reads(const CliPreviewItems *items, unsigned int at, unsigned int length, const char *text)
{
    return g_platform_guard->movable_buf_compare(
               &(CarcerMovableCfg){.cell = items->text_cell, .offset = at, .src = text, .bytes = length}) == 0;
}

// Whether the run `after` touches the end of the run `before` on its baseline, as the runs of one kerned word touch.
// It starts from 1.5pt before that end to 0.8pt after it. A space between two words is wider, as it shrinks to 1.8pt
// at most
static int runs_touch(const CliPreviewItem *before, const CliPreviewItem *after)
{
    const int gap = after->x - (before->x + before->width);
    return (before->type == CLI_PREVIEW_ITEM_TEXT) && (after->type == CLI_PREVIEW_ITEM_TEXT) &&
           (after->y == before->y) && (gap >= -150) && (gap <= 80);
}

// The letters of the run `run` of `items` into `out` of `capacity`, a ligature as the letters that it joins. The result
// is their count of bytes, 0 where they pass the capacity
static unsigned int run_letters(const CliPreviewItems *items, const CliPreviewItem *run, char *out,
                                unsigned int capacity)
{
    char bytes[256];
    if (run->length > EMBED_SIZEOF(bytes))
    {
        return 0u;
    }
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = items->text_cell, .offset = run->text, .dst = bytes, .bytes = run->length});
    const unsigned int file = latex_file_of(run->face, run->flags & (CLI_PREVIEW_BOLD | CLI_PREVIEW_ITALIC));
    unsigned int written = 0u;
    unsigned long long at = 0ULL;
    while (at < run->length)
    {
        unsigned long long size = 1ULL;
        const unsigned int code =
            EMBED_CALL(utf8_at.character, Utf8AtCfg, .text = bytes, .at = at, .size = run->length, .length = &size);
        size = (size != 0ULL) ? size : 1ULL;
        unsigned int parts[LATEX_LIGATURE_LONGEST];
        const unsigned int joined = latex_file_ligature_parts(file, code, parts);
        if (written + ((joined != 0u) ? joined : (unsigned int)size) > capacity)
        {
            return 0u;
        }
        // the letters of a ligature are ASCII, one byte each
        for (unsigned int part = 0u; part < joined; part += 1u)
        {
            out[written] = (char)parts[part];
            written += 1u;
        }
        if (joined == 0u)
        {
            memor.cpy(&(MemoriaCfg){.dst = out + written, .src = bytes + at, .bytes = size});
            written += (unsigned int)size;
        }
        at += size;
    }
    return written;
}

// Whether the letters of the run `run` of `items` read the start of the `length` bytes of `text`. Their count goes into
// `read_out`
static int run_reads(const CliPreviewItems *items, const CliPreviewItem *run, const char *text,
                     unsigned long long length, unsigned long long *read_out)
{
    char letters[256];
    const unsigned int count = run_letters(items, run, letters, EMBED_SIZEOF(letters));
    *read_out = count;
    return (count > 0u) && (count <= length) &&
           (memor.cmp(&(MemoriaCfg){.src = letters, .other = text, .bytes = count}) == 0);
}

// The runs of `items` from `at` that read `text` whole, as one run on one baseline. A kern splits a word into runs that
// touch, and no run touches either end of the word. The runs as one into `run_out`, and 1 where they read it
static int run_joined(const CliPreviewItems *items, unsigned int at, const char *text, CliPreviewItem *run_out)
{
    const unsigned long long length = CLI_UNITY_LENGTH(text);
    CliPreviewItem joined = item_of(items, at);
    unsigned long long read = 0ULL;
    if ((joined.type != CLI_PREVIEW_ITEM_TEXT) || !run_reads(items, &joined, text, length, &read))
    {
        return 0;
    }
    if (at > 0u)
    {
        const CliPreviewItem before = item_of(items, at - 1u);
        if (runs_touch(&before, &joined))
        {
            return 0;
        }
    }
    unsigned int next = at + 1u;
    for (; (read < length) && (next < items->items); next += 1u)
    {
        const CliPreviewItem run = item_of(items, next);
        unsigned long long more = 0ULL;
        if (!runs_touch(&joined, &run) || !run_reads(items, &run, text + read, length - read, &more))
        {
            return 0;
        }
        read += more;
        joined.width = (run.x + run.width) - joined.x;
    }
    if (next < items->items)
    {
        const CliPreviewItem after = item_of(items, next);
        if (runs_touch(&joined, &after))
        {
            return 0;
        }
    }
    *run_out = joined;
    return read == length;
}

// how many runs of `items` read `text` whole, and the last of them into `run_out` where that is not EMBED_NULL
static unsigned int runs_reading(const CliPreviewItems *items, const char *text, CliPreviewItem *run_out)
{
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < items->items; at += 1u)
    {
        CliPreviewItem run = {0};
        if (run_joined(items, at, text, &run))
        {
            count += 1u;
            if (run_out != EMBED_NULL)
            {
                *run_out = run;
            }
        }
    }
    return count;
}

// how many runs of `items` read exactly `text`, each alone, whether a run touches it or not
static unsigned int items_reading(const CliPreviewItems *items, const char *text)
{
    const unsigned int length = (unsigned int)CLI_UNITY_LENGTH(text);
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < items->items; at += 1u)
    {
        const CliPreviewItem run = item_of(items, at);
        char letters[256];
        const unsigned int read =
            (run.type == CLI_PREVIEW_ITEM_TEXT) ? run_letters(items, &run, letters, EMBED_SIZEOF(letters)) : 0u;
        count += ((read == length) && (memor.cmp(&(MemoriaCfg){.src = letters, .other = text, .bytes = length}) == 0))
                     ? 1u
                     : 0u;
    }
    return count;
}

// how many items of `items` are of the type `type`
static unsigned int items_of(const CliPreviewItems *items, unsigned int type)
{
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < items->items; at += 1u)
    {
        count += (item_of(items, at).type == type) ? 1u : 0u;
    }
    return count;
}

// `text` arranged into `items` on its pages
static void positioned(const char *text, CliPreviewItems *items)
{
    *items = (CliPreviewItems){0};
    TEST_ASSERT_EQUAL_INT(1, EMBED_CALL(cli_preview_latex.layout, CliPreviewLatexCfg, .text = text,
                                        .length = CLI_UNITY_LENGTH(text), .plugin = "tex", .items = items));
}

// the cells of `items` released
static void released(CliPreviewItems *items)
{
    if (items->cell != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(items->cell, g_preview_owner);
    }
    if (items->text_cell != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(items->text_cell, g_preview_owner);
    }
    *items = (CliPreviewItems){0};
}

void test_a_document_sets_its_heading_display_and_reference_in_blocks_sorted_by_top(void)
{
    static const char s_text[] = "\\documentclass{article}\n"
                                 "\\usepackage{amsmath}\n"
                                 "\\begin{document}\n"
                                 "\\section{Intro}\n"
                                 "Some text with $x^2$ in it.\n"
                                 "\\begin{equation}\n"
                                 "  a = \\frac{b}{c} \\label{eq:one}\n"
                                 "\\end{equation}\n"
                                 "See \\eqref{eq:one} and \\ref{eq:one}.\n"
                                 "\\end{document}\n";
    CliPreviewItems items;
    positioned(s_text, &items);
    TEST_ASSERT_TRUE(items.blocks >= 3u);
    // the equation's number and the reference to it read alike, and \ref reads the number alone
    TEST_ASSERT_EQUAL_UINT(2u, runs_reading(&items, "(1)", EMBED_NULL));
    TEST_ASSERT_TRUE(runs_reading(&items, "1.", EMBED_NULL) >= 1u);
    TEST_ASSERT_TRUE(runs_reading(&items, "text", EMBED_NULL) == 1u);
    // the preamble sets nothing
    TEST_ASSERT_EQUAL_UINT(0u, runs_reading(&items, "article", EMBED_NULL));
    // the fraction draws its bar
    TEST_ASSERT_TRUE(items_of(&items, CLI_PREVIEW_ITEM_RULE) >= 1u);
    int top = -1;
    for (unsigned int at = 0u; at < items.blocks; at += 1u)
    {
        const CliPreviewBlock block = block_of(&items, at);
        TEST_ASSERT_TRUE(block.top >= top);
        top = block.top;
    }
    // The roman text sets in the serif face and the math in the math face. Each run has its baseline at its foot,
    // and the two share the line's baseline
    CliPreviewItem run = {0};
    CliPreviewItem letter = {0};
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "Some", &run));
    TEST_ASSERT_EQUAL_UINT(CLI_PREVIEW_FACE_SERIF, run.face);
    TEST_ASSERT_TRUE((run.flags & CLI_PREVIEW_FOOT) != 0u);
    TEST_ASSERT_EQUAL_INT((int)run.size, run.height);
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "\xf0\x9d\x91\xa5", &letter));
    TEST_ASSERT_EQUAL_UINT(CLI_PREVIEW_FACE_MATH, letter.face);
    TEST_ASSERT_EQUAL_INT(run.y + run.height, letter.y + letter.height);
    // the section's title is bold
    CliPreviewItem heading = {0};
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "Intro", &heading));
    TEST_ASSERT_TRUE((heading.flags & CLI_PREVIEW_BOLD) != 0u);
    released(&items);
}

void test_a_paragraph_justifies_each_line_but_its_last(void)
{
    static const char s_text[] =
        "\\pagestyle{empty}The quick brown fox jumps over the lazy dog and keeps on running far across the field "
        "until the sun goes "
        "down behind the hills, where the quick brown fox jumps over the lazy dog once more and then it rests for "
        "the night beside the river that runs through the valley below the old stone bridge.\n";
    CliPreviewItems items;
    positioned(s_text, &items);
    // the right ends of the lines: every full line ends at the same right edge, the last one short of it
    int rights[64] = {0};
    int tops[64] = {0};
    unsigned int lines = 0u;
    for (unsigned int at = 0u; at < items.items; at += 1u)
    {
        const CliPreviewItem item = item_of(&items, at);
        if (item.type != CLI_PREVIEW_ITEM_TEXT)
        {
            continue;
        }
        if ((lines == 0u) || (item.y != tops[lines - 1u]))
        {
            TEST_ASSERT_TRUE(lines < 64u);
            tops[lines] = item.y;
            lines += 1u;
        }
        rights[lines - 1u] = item.x + item.width;
    }
    TEST_ASSERT_TRUE(lines >= 3u);
    for (unsigned int line = 1u; line + 1u < lines; line += 1u)
    {
        TEST_ASSERT_INT_WITHIN(20, rights[0], rights[line]);
    }
    TEST_ASSERT_TRUE(rights[lines - 1u] < rights[0] - 2);
    released(&items);
}

void test_a_macro_of_the_text_expands_where_it_is_used(void)
{
    static const char s_text[] = "\\newcommand{\\R}{\\mathbb{R}}\n"
                                 "\\newcommand{\\pair}[2]{(#1,#2)}\n"
                                 "Let $x \\in \\R$ and $\\pair{a}{b}$.\n";
    CliPreviewItems items;
    positioned(s_text, &items);
    // the double struck capital R stands in its letterlike place
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "\xe2\x84\x9d", EMBED_NULL));
    // the definitions themselves set nothing
    TEST_ASSERT_EQUAL_UINT(0u, runs_reading(&items, "newcommand", EMBED_NULL));
    released(&items);
}

void test_lists_label_each_item_and_a_table_rules_its_rows(void)
{
    static const char s_text[] = "\\begin{itemize}\n"
                                 "\\item first\n"
                                 "\\item second\n"
                                 "\\end{itemize}\n"
                                 "\\begin{enumerate}\n"
                                 "\\item one\n"
                                 "\\item two\n"
                                 "\\end{enumerate}\n"
                                 "\\begin{tabular}{|l|r|}\n"
                                 "\\hline\n"
                                 "a & b \\\\\n"
                                 "\\hline\n"
                                 "\\end{tabular}\n";
    CliPreviewItems items;
    positioned(s_text, &items);
    TEST_ASSERT_EQUAL_UINT(2u, runs_reading(&items, "\xe2\x80\xa2", EMBED_NULL));
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "1.", EMBED_NULL));
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "2.", EMBED_NULL));
    CliPreviewItem label = {0};
    CliPreviewItem text = {0};
    (void)runs_reading(&items, "1.", &label);
    (void)runs_reading(&items, "one", &text);
    // the label stands left of its item's text, on its line
    TEST_ASSERT_TRUE(label.x + label.width <= text.x);
    TEST_ASSERT_EQUAL_INT(text.y + text.height, label.y + label.height);
    // two hlines and three bars on the one row
    TEST_ASSERT_TRUE(items_of(&items, CLI_PREVIEW_ITEM_RULE) >= 5u);
    released(&items);
}

void test_a_relation_that_starts_the_right_cell_of_an_align_row_is_spaced_on_both_sides(void)
{
    static const char s_text[] = "\\begin{align*}\n"
                                 "  a &= b \\\\\n"
                                 "  cd &\\le e\n"
                                 "\\end{align*}\n";
    CliPreviewItems items;
    positioned(s_text, &items);
    // a thick space parts each relation from the cells on both sides. No run thus joins them
    TEST_ASSERT_EQUAL_UINT(0u, runs_reading(&items, "a=", EMBED_NULL));
    TEST_ASSERT_EQUAL_UINT(0u, runs_reading(&items, "=b", EMBED_NULL));
    CliPreviewItem equals = {0};
    CliPreviewItem less = {0};
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "=", &equals));
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "\xe2\x89\xa4", &less));
    // the relations of the two rows start at one column
    TEST_ASSERT_INT_WITHIN(10, equals.x, less.x);
    released(&items);
}

void test_implies_sets_the_long_double_arrow_as_a_relation(void)
{
    static const char s_text[] = "Then $p \\implies q$ and $r \\impliedby s$.\n";
    CliPreviewItems items;
    positioned(s_text, &items);
    CliPreviewItem before = {0};
    CliPreviewItem arrow = {0};
    // the math italic p, then the long double arrows
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "\xf0\x9d\x91\x9d", &before));
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "\xe2\x9f\xb9", &arrow));
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "\xe2\x9f\xb8", EMBED_NULL));
    // amsmath sets \implies as \;\Longrightarrow\;, a thick space and the relation's own thick space on each side
    TEST_ASSERT_TRUE(arrow.x - (before.x + before.width) >= 80);
    released(&items);
}

void test_a_formula_longer_than_its_line_breaks_after_a_relation_or_a_binary_atom(void)
{
    static const char s_text[] =
        "Words before it: $a_1 + a_2 + a_3 + a_4 + a_5 + a_6 + a_7 + a_8 + a_9 = b_1 + b_2 + b_3 + "
        "b_4 + b_5 + b_6 + b_7 + b_8 + b_9 + c_1 + c_2 + c_3 + c_4 + c_5$ and words after it.\n";
    CliPreviewItems items;
    positioned(s_text, &items);
    // The runs of the math face sit on more than one line, and no line passes the measure's right end. The class
    // centers the measure on the page. Its right end is as far from the page's right as its left is from the left. The
    // first line starts at the paragraph's 15pt indent
    CliPreviewItem words = {0};
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "Words", &words));
    const int right = items.page_width - (words.x - 1500);
    int first_y = -1;
    int other_lines = 0;
    for (unsigned int at = 0u; at < items.items; at += 1u)
    {
        const CliPreviewItem item = item_of(&items, at);
        if ((item.type != CLI_PREVIEW_ITEM_TEXT) || (item.face != CLI_PREVIEW_FACE_MATH))
        {
            continue;
        }
        first_y = (first_y < 0) ? item.y : first_y;
        other_lines += (item.y > first_y + item.height) ? 1 : 0;
        TEST_ASSERT_TRUE(item.x + item.width <= right + 10);
    }
    TEST_ASSERT_TRUE(other_lines > 0);
    released(&items);
}

void test_a_command_the_layout_does_not_know_shows_in_the_signal(void)
{
    static const char s_text[] = "A \\nosuchthing here.\n";
    CliPreviewItems items;
    positioned(s_text, &items);
    // the name runs in the monospaced alphabet after its backslash, one run in the signal
    unsigned int signals = 0u;
    for (unsigned int at = 0u; at < items.items; at += 1u)
    {
        const CliPreviewItem item = item_of(&items, at);
        signals += ((item.type == CLI_PREVIEW_ITEM_TEXT) && (item.role == CLI_PREVIEW_ROLE_SIGNAL)) ? 1u : 0u;
    }
    TEST_ASSERT_EQUAL_UINT(1u, signals);
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "A", EMBED_NULL));
    released(&items);
}

// the bottom of the run `run`, where its baseline is
static int baseline_of(const CliPreviewItem *run)
{
    return run->y + run->height;
}

void test_the_article_class_sets_its_text_block_on_letter_paper_with_the_page_number_at_its_foot(void)
{
    static const char s_text[] = "\\documentclass{article}\n"
                                 "\\begin{document}\n"
                                 "Hello world.\n"
                                 "\\end{document}\n";
    CliPreviewItems items;
    positioned(s_text, &items);
    // letter paper is 614.295pt by 794.97pt, and a page has 12pt of gap above it
    TEST_ASSERT_EQUAL_UINT(1u, items.pages);
    TEST_ASSERT_EQUAL_INT(61430, items.page_width);
    TEST_ASSERT_EQUAL_INT(79497, items.page_height);
    TEST_ASSERT_EQUAL_INT(1200, items.page_gap);
    // The measure starts 1in and \oddsidemargin of 62pt in, and the paragraph's 15pt indent after that. The text block
    // is 1in, \topmargin of 16pt, \headheight and \headsep down. The first baseline is \topskip below its top
    CliPreviewItem hello = {0};
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "Hello", &hello));
    TEST_ASSERT_INT_WITHIN(10, 13430 + 1500, hello.x);
    TEST_ASSERT_INT_WITHIN(10, 1200 + 12530 + 1000, baseline_of(&hello));
    TEST_ASSERT_EQUAL_UINT(1000u, hello.size);
    // the page's number is \footskip under the 550pt text block, centered on the measure
    CliPreviewItem number = {0};
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "1", &number));
    TEST_ASSERT_INT_WITHIN(10, 1200 + 12530 + 55000 + 3000, baseline_of(&number));
    TEST_ASSERT_INT_WITHIN(10, 13430 + 17250, number.x + (number.width / 2));
    released(&items);
}

void test_the_words_of_a_last_line_stand_a_space_of_the_face_apart(void)
{
    if (!serif_measured())
    {
        TEST_IGNORE_MESSAGE("no Linux Libertine on this machine");
    }
    static const char s_text[] = "\\pagestyle{empty}Let it be smooth at its right end.\n";
    CliPreviewItems items;
    positioned(s_text, &items);
    // the runs of the line's words, each apart from the last by the face's space of about 2.7pt
    static const char *const s_words[] = {"Let", "it", "be", "smooth", "at", "its", "right", "end."};
    CliPreviewItem last = {0};
    for (unsigned int at = 0u; at < 8u; at += 1u)
    {
        CliPreviewItem word = {0};
        char shown[64];
        VerbaLinea line = {.out = shown, .capacity = EMBED_SIZEOF(shown)};
        mmgr_line_put(&line, "the word ");
        mmgr_line_put(&line, s_words[at]);
        (void)mmgr_line_finish(&line);
        TEST_ASSERT_EQUAL_UINT_MESSAGE(1u, runs_reading(&items, s_words[at], &word), shown);
        if (at > 0u)
        {
            TEST_ASSERT_INT_WITHIN_MESSAGE(40, 270, word.x - (last.x + last.width), shown);
        }
        last = word;
    }
    released(&items);
}

void test_a_size_option_a_paper_and_a_set_length_move_the_text_block(void)
{
    static const char s_text[] = "\\documentclass[12pt,a4paper]{article}\n"
                                 "\\setlength{\\parindent}{0pt}\n"
                                 "\\begin{document}\n"
                                 "First paragraph.\n"
                                 "\n"
                                 "Second paragraph.\n"
                                 "\\end{document}\n";
    CliPreviewItems items;
    positioned(s_text, &items);
    // a4 paper is 210mm wide, and the 12pt measure of 390pt starts 1in and 31pt in
    TEST_ASSERT_EQUAL_INT(59751, items.page_width);
    CliPreviewItem first = {0};
    CliPreviewItem second = {0};
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "First", &first));
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "Second", &second));
    TEST_ASSERT_INT_WITHIN(10, 10330, first.x);
    TEST_ASSERT_EQUAL_UINT(1200u, second.size);
    // the paragraph's indent is the 0pt that the text set, and the baselines are the 12pt class's 14.5pt apart
    TEST_ASSERT_EQUAL_INT(first.x, second.x);
    TEST_ASSERT_INT_WITHIN(10, 1450, baseline_of(&second) - baseline_of(&first));
    released(&items);
}

void test_the_geometry_package_and_the_line_spread_set_the_margins_and_the_baselines(void)
{
    static const char s_text[] = "\\documentclass{article}\n"
                                 "\\usepackage[margin=1in]{geometry}\n"
                                 "\\linespread{2}\n"
                                 "\\begin{document}\n"
                                 "One.\n"
                                 "\n"
                                 "Two.\n"
                                 "\\end{document}\n";
    CliPreviewItems items;
    positioned(s_text, &items);
    CliPreviewItem one = {0};
    CliPreviewItem two = {0};
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "One.", &one));
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "Two.", &two));
    // the text block starts one inch in and one inch down, and the paragraph's 15pt indent is inside it
    TEST_ASSERT_INT_WITHIN(10, 7230 + 1500, one.x);
    TEST_ASSERT_INT_WITHIN(10, 1200 + 7230 + 1000, baseline_of(&one));
    // the baselines are twice the 12pt baselineskip apart
    TEST_ASSERT_INT_WITHIN(10, 2400, baseline_of(&two) - baseline_of(&one));
    released(&items);
}

void test_newgeometry_sets_a_new_block_on_the_next_page_and_restoregeometry_puts_the_first_back(void)
{
    static const char s_text[] = "\\documentclass{article}\n"
                                 "\\usepackage[margin=1in]{geometry}\n"
                                 "\\begin{document}\n"
                                 "\\noindent One.\n"
                                 "\\newgeometry{left=2in,right=1in,top=1in}\n"
                                 "\\noindent Two.\n"
                                 "\\restoregeometry\n"
                                 "\\noindent Three.\n"
                                 "\\end{document}\n";
    CliPreviewItems items;
    positioned(s_text, &items);
    CliPreviewItem one = {0};
    CliPreviewItem two = {0};
    CliPreviewItem three = {0};
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "One.", &one));
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "Two.", &two));
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "Three.", &three));
    // each sits on a page of its own, one inch in, then two inches in, then one inch in again
    TEST_ASSERT_INT_WITHIN(10, 7230, one.x);
    TEST_ASSERT_INT_WITHIN(10, 14450, two.x);
    TEST_ASSERT_INT_WITHIN(10, 7230, three.x);
    TEST_ASSERT_TRUE(two.y > one.y + 70000);
    TEST_ASSERT_TRUE(three.y > two.y + 70000);
    // the new block starts one inch down on its page, as the first did, to the pixel that a page top rounds to
    TEST_ASSERT_INT_WITHIN(10, baseline_of(&two) - baseline_of(&one), baseline_of(&three) - baseline_of(&two));
    released(&items);
}

// the source line of the one run of `items` that reads `text`
static unsigned int line_reading(const CliPreviewItems *items, const char *text)
{
    CliPreviewItem run = {0};
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(items, text, &run));
    return run.line;
}

void test_input_and_include_read_their_files_from_the_folder_at_the_line_of_their_command(void)
{
    char folder[PATH_MAX_LEN];
    cli_unity_folder("latex_include", folder);
    cli_unity_file(folder, "part.tex", "Alpha\n\nBeta\n");
    cli_unity_file(folder, "one.tex", "Gamma\n\n\\input{inner}\n");
    cli_unity_file(folder, "inner.tex", "Delta\n");
    static const char s_text[] = "Zero\n\n"
                                 "\\input{part}\n\n"
                                 "Omega\n\n"
                                 "\\include{one}\n\n"
                                 "Last\n\n"
                                 "\\InputIfFileExists{none}{Yes}{No}\n";
    CliPreviewItems items = {0};
    TEST_ASSERT_EQUAL_INT(1, EMBED_CALL(cli_preview_latex.layout, CliPreviewLatexCfg, .text = s_text,
                                        .length = CLI_UNITY_LENGTH(s_text), .folder = folder, .plugin = "tex",
                                        .items = &items));
    // each file's runs take the line of the command that reads it, and the lines after it keep their own. A run takes
    // the line that its paragraph starts on
    TEST_ASSERT_EQUAL_UINT(0u, line_reading(&items, "Zero"));
    TEST_ASSERT_EQUAL_UINT(2u, line_reading(&items, "Alpha"));
    TEST_ASSERT_EQUAL_UINT(2u, line_reading(&items, "Beta"));
    TEST_ASSERT_EQUAL_UINT(4u, line_reading(&items, "Omega"));
    TEST_ASSERT_EQUAL_UINT(6u, line_reading(&items, "Gamma"));
    TEST_ASSERT_EQUAL_UINT(6u, line_reading(&items, "Delta"));
    TEST_ASSERT_EQUAL_UINT(8u, line_reading(&items, "Last"));
    TEST_ASSERT_EQUAL_UINT(10u, line_reading(&items, "No"));
    TEST_ASSERT_EQUAL_UINT(0u, runs_reading(&items, "Yes", EMBED_NULL));
    // \include sets its file on a page of its own
    TEST_ASSERT_EQUAL_UINT(3u, items.pages);
    released(&items);
}

// The paper in `folder` set out: its signals each printed, and how many there are. The pages print after them
static unsigned int paper_signals(const char *folder)
{
    char path[PATH_MAX_LEN];
    VerbaLinea line = {path, EMBED_SIZEOF(path), 0ULL};
    mmgr_line_put(&line, folder);
    mmgr_line_put(&line, "/main.tex");
    unsigned long long size = 0ULL;
    if ((mmgr_line_finish(&line) == 0ULL) || !platform_file_size(path, &size))
    {
        return 0u;
    }
    char *const text = g_platform_guard->temporary_buf_alloc(size + 1ULL, g_preview_owner);
    TEST_ASSERT_NOT_NULL(text);
    unsigned long long got = 0ULL;
    TEST_ASSERT_TRUE(platform_file_read(path, text, size + 1ULL, &got));
    CliPreviewItems items = {0};
    TEST_ASSERT_EQUAL_INT_MESSAGE(1,
                                  EMBED_CALL(cli_preview_latex.layout, CliPreviewLatexCfg, .text = text, .length = got,
                                             .folder = folder, .plugin = "tex", .items = &items),
                                  folder);
    unsigned int signals = 0u;
    for (unsigned int at = 0u; at < items.items; at += 1u)
    {
        const CliPreviewItem run = item_of(&items, at);
        if ((run.type != CLI_PREVIEW_ITEM_TEXT) || (run.role != CLI_PREVIEW_ROLE_SIGNAL))
        {
            continue;
        }
        char shown[PATH_MAX_LEN];
        VerbaLinea said = {shown, EMBED_SIZEOF(shown), 0ULL};
        mmgr_line_put(&said, folder);
        mmgr_line_put(&said, " line ");
        mmgr_line_decimal(&said, run.line + 1u, 1u);
        mmgr_line_put(&said, ": ");
        char name[64] = {0};
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = items.text_cell, .offset = run.text, .dst = name, .bytes = (run.length < 63u) ? run.length : 63u});
        mmgr_line_put(&said, name);
        if (mmgr_line_finish(&said) != 0ULL)
        {
            TEST_MESSAGE(shown);
        }
        signals += 1u;
    }
    char pages[PATH_MAX_LEN];
    VerbaLinea counted = {pages, EMBED_SIZEOF(pages), 0ULL};
    mmgr_line_put(&counted, folder);
    mmgr_line_put(&counted, " pages ");
    mmgr_line_decimal(&counted, items.pages, 1u);
    if (mmgr_line_finish(&counted) != 0ULL)
    {
        TEST_MESSAGE(pages);
    }
    released(&items);
    g_platform_guard->buf_release(text, g_preview_owner);
    return signals;
}

// the papers that a walk set out, and the signals in them all
typedef struct
{
    unsigned int papers;
    unsigned int signals;
} PaperSignals;

// one paper of the walk set out and counted
static void paper_set_out(void *context, const char *folder)
{
    PaperSignals *const counted = (PaperSignals *)context;
    counted->signals += paper_signals(folder);
    counted->papers += 1u;
}

void test_each_research_paper_of_the_tree_sets_with_no_command_unknown(void)
{
    PaperSignals counted = {0};
    cli_unity_papers(paper_set_out, &counted);
    TEST_ASSERT_TRUE(counted.papers > 0u);
    TEST_ASSERT_EQUAL_UINT(0u, counted.signals);
}

// the distance between the baselines of the runs `upper` and `lower` that `items` sets
static int rows_apart(const CliPreviewItems *items, const char *upper, const char *lower)
{
    CliPreviewItem first = {0};
    CliPreviewItem second = {0};
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(items, upper, &first));
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(items, lower, &second));
    return baseline_of(&second) - baseline_of(&first);
}

void test_arraystretch_scales_the_rows_of_a_table_inside_its_group(void)
{
    static const char s_text[] = "\\begin{tabular}{ll}\n"
                                 "a & b \\\\\n"
                                 "c & d \\\\\n"
                                 "\\end{tabular}\n"
                                 "\n"
                                 "{\\renewcommand{\\arraystretch}{2}\n"
                                 "\\begin{tabular}{ll}\n"
                                 "e & f \\\\\n"
                                 "g & h \\\\\n"
                                 "\\end{tabular}}\n"
                                 "\n"
                                 "{\\def\\arraystretch{1.5}\n"
                                 "\\begin{tabular}{ll}\n"
                                 "i & j \\\\\n"
                                 "k & l \\\\\n"
                                 "\\end{tabular}}\n"
                                 "\n"
                                 "\\begin{tabular}{ll}\n"
                                 "m & n \\\\\n"
                                 "o & p \\\\\n"
                                 "\\end{tabular}\n";
    CliPreviewItems items;
    positioned(s_text, &items);
    // a row's strut is 0.7 and 0.3 of the 12pt baselineskip, and a stretch scales it inside its group alone
    const int plain = rows_apart(&items, "a", "c");
    TEST_ASSERT_INT_WITHIN(10, 1200, plain);
    TEST_ASSERT_INT_WITHIN(10, 2 * plain, rows_apart(&items, "e", "g"));
    TEST_ASSERT_INT_WITHIN(10, (3 * plain) / 2, rows_apart(&items, "i", "k"));
    TEST_ASSERT_INT_WITHIN(10, plain, rows_apart(&items, "m", "o"));
    released(&items);
}

#define PAGE_PARAGRAPH "Another paragraph of the text.\n\n"
#define PAGE_TEN                                                                                                       \
    PAGE_PARAGRAPH PAGE_PARAGRAPH PAGE_PARAGRAPH PAGE_PARAGRAPH PAGE_PARAGRAPH PAGE_PARAGRAPH PAGE_PARAGRAPH           \
        PAGE_PARAGRAPH PAGE_PARAGRAPH PAGE_PARAGRAPH

void test_a_text_longer_than_a_page_breaks_onto_the_next_with_its_footnote_at_its_page_foot(void)
{
    static const char s_text[] = "\\documentclass{article}\n"
                                 "\\begin{document}\n"
                                 "First\\footnote{Footnoted} paragraph.\n"
                                 "\n" PAGE_TEN PAGE_TEN PAGE_TEN PAGE_TEN PAGE_TEN PAGE_TEN "\\end{document}\n";
    CliPreviewItems items;
    positioned(s_text, &items);
    TEST_ASSERT_EQUAL_UINT(2u, items.pages);
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "2", EMBED_NULL));
    // The footnote ends less than a line above the foot of the first page's text block, under every line of the text
    // on that page. The lines that the page cannot hold go to the second page, whose text block starts a page and a
    // gap down
    const int foot = 1200 + 12527 + 55000;
    const int second_top = 1200 + 79497 + 1200 + 12527;
    CliPreviewItem note = {0};
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "Footnoted", &note));
    TEST_ASSERT_TRUE(baseline_of(&note) <= foot);
    TEST_ASSERT_TRUE(baseline_of(&note) > foot - 1200);
    unsigned int first_page = 0u;
    unsigned int second_page = 0u;
    for (unsigned int at = 0u; at < items.items; at += 1u)
    {
        const CliPreviewItem item = item_of(&items, at);
        if ((item.type != CLI_PREVIEW_ITEM_TEXT) || !text_reads(&items, item.text, 7u, "Another"))
        {
            continue;
        }
        TEST_ASSERT_TRUE((baseline_of(&item) < baseline_of(&note) - 700) || (baseline_of(&item) > second_top));
        first_page += (baseline_of(&item) < second_top) ? 1u : 0u;
        second_page += (baseline_of(&item) > second_top) ? 1u : 0u;
    }
    TEST_ASSERT_EQUAL_UINT(60u, first_page + second_page);
    TEST_ASSERT_TRUE(first_page > 30u);
    TEST_ASSERT_TRUE(second_page > 0u);
    released(&items);
}

#define TABLE_ROW "Key & value \\\\\n"
#define TABLE_TEN TABLE_ROW TABLE_ROW TABLE_ROW TABLE_ROW TABLE_ROW TABLE_ROW TABLE_ROW TABLE_ROW TABLE_ROW TABLE_ROW

void test_a_longtable_repeats_its_head_on_each_page_and_wraps_its_paragraph_cells(void)
{
    static const char s_text[] = "\\documentclass{article}\n"
                                 "\\begin{document}\n"
                                 "\\setlength{\\LTleft}{0pt}\n"
                                 "\\begin{longtable}{@{}l p{\\dimexpr 0.3\\linewidth-2\\tabcolsep\\relax}@{}}\n"
                                 "Name & Meaning \\\\\n"
                                 "\\hline\n"
                                 "\\endhead\n"
                                 "\\hline\n"
                                 "\\multicolumn{2}{r}{continued} \\\\\n"
                                 "\\endfoot\n"
                                 "\\hline\n"
                                 "\\endlastfoot\n"
                                 "Wrap & one two three four five six seven eight nine ten \\\\\n" TABLE_TEN TABLE_TEN
                                     TABLE_TEN TABLE_TEN TABLE_TEN TABLE_TEN "\\end{longtable}\n"
                                 "\\end{document}\n";
    CliPreviewItems items;
    positioned(s_text, &items);
    // Sixty rows of 12pt do not fit the 550pt text block. Each page starts with the head, and the foot closes each page
    // but the last
    TEST_ASSERT_EQUAL_UINT(2u, items.pages);
    TEST_ASSERT_EQUAL_UINT(2u, runs_reading(&items, "Name", EMBED_NULL));
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "continued", EMBED_NULL));
    TEST_ASSERT_EQUAL_UINT(60u, runs_reading(&items, "Key", EMBED_NULL));
    // with \LTleft at 0pt and @{} at the left edge, the first column starts at the left of the measure
    CliPreviewItem name = {0};
    (void)runs_reading(&items, "Name", &name);
    TEST_ASSERT_INT_WITHIN(10, 13430, name.x);
    // the paragraph cell is 0.3 of the 345pt measure, less the two column gaps, and its text wraps inside it
    CliPreviewItem one = {0};
    CliPreviewItem ten = {0};
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "one", &one));
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "ten", &ten));
    TEST_ASSERT_TRUE(baseline_of(&ten) > baseline_of(&one));
    TEST_ASSERT_TRUE(ten.x + ten.width <= one.x + 9150);
    released(&items);
}

// the place of a page's top and the gap above it, in hundredths of a point: the pages stand one under the other
#define PAGE_PITCH (1200 + 79497)

// the head and the foot of a long table of booktabs around rows that read "Key", each a line
#define BOOKTABS_HEAD                                                                                                  \
    "\\documentclass{article}\n\\usepackage{booktabs,longtable}\n\\begin{document}\n\\vspace{00pt}\n"                  \
    "\\begin{longtable}{ll}\n\\toprule\nName & Meaning \\\\\n\\midrule\n\\endhead\n"
// the place of the two digits of the \vspace above the table in BOOKTABS_HEAD
#define BOOKTABS_SPACE 81u
#define BOOKTABS_FOOT "\\bottomrule\n\\end{longtable}\nAfter.\n\\end{document}\n"

// The text of a long table of booktabs with `rows` rows written into `text`, its end byte 0 with it. The buffer holds
// the head, the foot and BOOKTABS_ROWS rows
#define BOOKTABS_ROWS 64u
static void booktabs_written(char *text, unsigned int rows)
{
    unsigned long long at = EMBED_SIZEOF(BOOKTABS_HEAD) - 1u;
    memor.cpy(&(MemoriaCfg){.dst = text, .src = BOOKTABS_HEAD, .bytes = at});
    for (unsigned int row = 0u; (row < rows) && (row < BOOKTABS_ROWS); row += 1u)
    {
        memor.cpy(&(MemoriaCfg){.dst = text + at, .src = TABLE_ROW, .bytes = EMBED_SIZEOF(TABLE_ROW) - 1u});
        at += EMBED_SIZEOF(TABLE_ROW) - 1u;
    }
    memor.cpy(&(MemoriaCfg){.dst = text + at, .src = BOOKTABS_FOOT, .bytes = EMBED_SIZEOF(BOOKTABS_FOOT)});
}
#define BOOKTABS_BYTES                                                                                                 \
    (EMBED_SIZEOF(BOOKTABS_HEAD) + (BOOKTABS_ROWS * (EMBED_SIZEOF(TABLE_ROW) - 1u)) + EMBED_SIZEOF(BOOKTABS_FOOT))

void test_the_bottom_rule_of_a_long_table_stays_on_the_page_of_its_last_row(void)
{
    // Longtable and booktabs put \nobreak before a rule. The page thus breaks before the last row and not under it. A
    // space above the table from 0pt to 11pt moves its rows through one row's pitch. Some count of rows ends the table
    // at the foot of the first page. For that count, one of the spaces leaves room for the last row and not for the
    // rule
    static char s_text[BOOKTABS_BYTES];
    for (unsigned int layout = 0u; layout < 60u; layout += 1u)
    {
        const unsigned int rows = 42u + (layout / 12u);
        const unsigned int space = layout % 12u;
        booktabs_written(s_text, rows);
        TEST_ASSERT_TRUE((s_text[BOOKTABS_SPACE] == '0') && (s_text[BOOKTABS_SPACE + 2u] == 'p'));
        s_text[BOOKTABS_SPACE] = (char)('0' + (space / 10u));
        s_text[BOOKTABS_SPACE + 1u] = (char)('0' + (space % 10u));
        CliPreviewItems items;
        positioned(s_text, &items);
        int last_row = 0;
        int last_rule = 0;
        for (unsigned int at = 0u; at < items.items; at += 1u)
        {
            const CliPreviewItem item = item_of(&items, at);
            CliPreviewItem row = {0};
            last_rule = ((item.type == CLI_PREVIEW_ITEM_RULE) && (baseline_of(&item) > last_rule)) ? baseline_of(&item)
                                                                                                   : last_rule;
            last_row =
                (run_joined(&items, at, "Key", &row) && (baseline_of(&row) > last_row)) ? baseline_of(&row) : last_row;
        }
        TEST_ASSERT_EQUAL_UINT(rows, runs_reading(&items, "Key", EMBED_NULL));
        TEST_ASSERT_EQUAL_INT(last_row / PAGE_PITCH, last_rule / PAGE_PITCH);
        released(&items);
    }
}

void test_the_text_after_a_long_table_stands_ltpost_and_a_baseline_under_its_bottom_rule(void)
{
    // The head of the table ends in a rule. The list after the table thus has a depth of 0. The line after it takes
    // \LTpost, 12pt, and a whole baselineskip of 12pt
    static char s_text[BOOKTABS_BYTES];
    booktabs_written(s_text, 3u);
    CliPreviewItems items;
    positioned(s_text, &items);
    CliPreviewItem after = {0};
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "After.", &after));
    int bottom = 0;
    for (unsigned int at = 0u; at < items.items; at += 1u)
    {
        const CliPreviewItem item = item_of(&items, at);
        bottom = ((item.type == CLI_PREVIEW_ITEM_RULE) && (baseline_of(&item) > bottom)) ? baseline_of(&item) : bottom;
    }
    TEST_ASSERT_INT_WITHIN(20, 2400, baseline_of(&after) - bottom);
    released(&items);
}

// the distance from the baseline of the run that reads `first` to the baseline of the run that reads "After." in the
// text `text`
static int display_span(const char *text, const char *first)
{
    CliPreviewItems items;
    positioned(text, &items);
    CliPreviewItem above = {0};
    CliPreviewItem after = {0};
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, first, &above));
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "After.", &after));
    released(&items);
    return baseline_of(&after) - baseline_of(&above);
}

void test_a_display_under_a_short_line_takes_the_short_skips(void)
{
    // The line above the first display ends far left of the formula. That display takes 0pt above and 6pt below.
    // The line above the second reaches past its middle. That display takes 10pt above and below
    static const char s_short[] = "\\documentclass{article}\n"
                                  "\\begin{document}\n"
                                  "\\noindent Short.\n"
                                  "\\[ x \\]\n"
                                  "\\noindent After.\n"
                                  "\\end{document}\n";
    static const char s_long[] = "\\documentclass{article}\n"
                                 "\\begin{document}\n"
                                 "\\noindent The line that reaches past the middle of it.\n"
                                 "\\[ x \\]\n"
                                 "\\noindent After.\n"
                                 "\\end{document}\n";
    TEST_ASSERT_INT_WITHIN(20, 1000 + 400, display_span(s_long, "middle") - display_span(s_short, "Short."));
}

#define NOTE_TEN "note note note note note note note note note note "
#define NOTE_FIFTY NOTE_TEN NOTE_TEN NOTE_TEN NOTE_TEN NOTE_TEN

void test_a_footnote_that_the_page_cannot_hold_splits_and_its_rest_ends_at_the_next_page_foot(void)
{
    static const char s_text[] =
        "\\documentclass{article}\n"
        "\\begin{document}\n" PAGE_TEN PAGE_TEN PAGE_TEN PAGE_TEN
        "Marked\\footnote{Alpha " NOTE_FIFTY NOTE_FIFTY NOTE_FIFTY NOTE_FIFTY NOTE_FIFTY NOTE_FIFTY
        "Omega.} here.\n\n" PAGE_TEN PAGE_TEN "\\end{document}\n";
    CliPreviewItems items;
    positioned(s_text, &items);
    // The mark stays on the first page, and the footnote's first lines go to that page's foot. The rest goes to the
    // second page, and its last baseline is at that page's foot. Each word of the footnote sets once
    const int foot = 1200 + 12527 + 55000;
    const int second_top = 1200 + 79497 + 1200 + 12527;
    CliPreviewItem marked = {0};
    CliPreviewItem alpha = {0};
    CliPreviewItem omega = {0};
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "Marked", &marked));
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "Alpha", &alpha));
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "Omega.", &omega));
    TEST_ASSERT_TRUE(baseline_of(&marked) < baseline_of(&alpha));
    TEST_ASSERT_TRUE(baseline_of(&alpha) <= foot);
    TEST_ASSERT_INT_WITHIN(10, second_top + 55000, baseline_of(&omega));
    released(&items);
}

// the page that the run `run` is on, counted from 0
static int page_of(const CliPreviewItem *run)
{
    return baseline_of(run) / PAGE_PITCH;
}

void test_a_top_float_goes_above_the_text_that_came_before_it_on_its_page(void)
{
    static const char s_text[] = "\\documentclass{article}\n"
                                 "\\begin{document}\n"
                                 "Before the float.\n"
                                 "\n"
                                 "\\begin{figure}[t]\n"
                                 "Boxed\n"
                                 "\\caption{Topped}\n"
                                 "\\end{figure}\n"
                                 "\n"
                                 "After the float.\n"
                                 "\\end{document}\n";
    CliPreviewItems items;
    positioned(s_text, &items);
    // LaTeX's \@addtotoporbot puts the float at the top of the page that it came on, and the text stays under it
    CliPreviewItem before = {0};
    CliPreviewItem boxed = {0};
    CliPreviewItem topped = {0};
    CliPreviewItem after = {0};
    TEST_ASSERT_EQUAL_UINT(1u, items.pages);
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "Before", &before));
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "Boxed", &boxed));
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "Topped", &topped));
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "After", &after));
    TEST_ASSERT_TRUE(baseline_of(&boxed) < baseline_of(&topped));
    TEST_ASSERT_TRUE(baseline_of(&topped) < baseline_of(&before));
    TEST_ASSERT_TRUE(baseline_of(&before) < baseline_of(&after));
    // the float goes away from the text. The paragraph after it thus takes its indent
    TEST_ASSERT_EQUAL_INT(before.x, after.x);
    released(&items);
}

void test_a_top_float_past_topnumber_waits_for_the_top_of_the_next_page(void)
{
    static const char s_text[] = "\\documentclass{article}\n"
                                 "\\setcounter{topnumber}{1}\n"
                                 "\\begin{document}\n"
                                 "First words.\n"
                                 "\n"
                                 "\\begin{figure}[t]\n"
                                 "One\n"
                                 "\\end{figure}\n"
                                 "\\begin{figure}[t]\n"
                                 "Two\n"
                                 "\\end{figure}\n"
                                 "\n" PAGE_TEN PAGE_TEN PAGE_TEN PAGE_TEN PAGE_TEN PAGE_TEN "\\end{document}\n";
    CliPreviewItems items;
    positioned(s_text, &items);
    // the first float takes the top of the first page. The page takes one top float. The second thus goes to the top
    // of the next page, above the text that the page carries over
    CliPreviewItem first = {0};
    CliPreviewItem one = {0};
    CliPreviewItem two = {0};
    TEST_ASSERT_EQUAL_UINT(2u, items.pages);
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "First", &first));
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "One", &one));
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "Two", &two));
    TEST_ASSERT_EQUAL_INT(0, page_of(&one));
    TEST_ASSERT_TRUE(baseline_of(&one) < baseline_of(&first));
    TEST_ASSERT_EQUAL_INT(1, page_of(&two));
    for (unsigned int at = 0u; at < items.items; at += 1u)
    {
        const CliPreviewItem item = item_of(&items, at);
        if ((item.type == CLI_PREVIEW_ITEM_TEXT) && text_reads(&items, item.text, 7u, "Another") &&
            (page_of(&item) == 1))
        {
            TEST_ASSERT_TRUE(baseline_of(&two) < baseline_of(&item));
        }
    }
    released(&items);
}

void test_a_page_float_and_the_floats_that_a_clearpage_flushes_take_pages_of_their_own(void)
{
    static const char s_text[] = "\\documentclass{article}\n"
                                 "\\setcounter{totalnumber}{0}\n"
                                 "\\begin{document}\n"
                                 "Text first.\n"
                                 "\n"
                                 "\\begin{figure}[p]\n"
                                 "Paged\n"
                                 "\\end{figure}\n"
                                 "\\begin{table}[tb]\n"
                                 "Held\n"
                                 "\\end{table}\n"
                                 "\\clearpage\n"
                                 "Text last.\n"
                                 "\\end{document}\n";
    CliPreviewItems items;
    positioned(s_text, &items);
    // The page float is too small for \floatpagefraction, and it waits. The page takes no float under totalnumber,
    // and the table waits too. The command \clearpage puts both on a page of floats. The text after it starts the page
    // after that
    CliPreviewItem first = {0};
    CliPreviewItem paged = {0};
    CliPreviewItem held = {0};
    CliPreviewItem last = {0};
    TEST_ASSERT_EQUAL_UINT(3u, items.pages);
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "first.", &first));
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "Paged", &paged));
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "Held", &held));
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "last.", &last));
    TEST_ASSERT_EQUAL_INT(0, page_of(&first));
    TEST_ASSERT_EQUAL_INT(1, page_of(&paged));
    TEST_ASSERT_EQUAL_INT(1, page_of(&held));
    TEST_ASSERT_TRUE(baseline_of(&paged) < baseline_of(&held));
    TEST_ASSERT_EQUAL_INT(2, page_of(&last));
    released(&items);
}

void test_a_float_inside_a_paragraph_leaves_the_paragraph_whole_and_sets_after_it(void)
{
    static const char s_text[] = "\\documentclass{article}\n"
                                 "\\begin{document}\n"
                                 "Lead words\n"
                                 "\\begin{figure}[h]\n"
                                 "Inside\n"
                                 "\\end{figure}\n"
                                 "trail words.\n"
                                 "\n"
                                 "Next words.\n"
                                 "\\end{document}\n";
    CliPreviewItems items;
    positioned(s_text, &items);
    // the words on both sides of the float stay on one line, a space apart, and the float sets under their paragraph
    CliPreviewItem lead = {0};
    CliPreviewItem trail = {0};
    CliPreviewItem inside = {0};
    CliPreviewItem next = {0};
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "Lead", &lead));
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "trail", &trail));
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "Inside", &inside));
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "Next", &next));
    TEST_ASSERT_EQUAL_INT(baseline_of(&lead), baseline_of(&trail));
    TEST_ASSERT_TRUE(baseline_of(&trail) < baseline_of(&inside));
    TEST_ASSERT_TRUE(baseline_of(&inside) < baseline_of(&next));
    TEST_ASSERT_EQUAL_INT(lead.x, next.x);
    released(&items);
}

void test_a_caption_of_the_caption_package_hangs_its_lines_under_its_text_in_its_font(void)
{
    static const char s_text[] = "\\documentclass{article}\n"
                                 "\\usepackage[format=hang,labelsep=period,font=small]{caption}\n"
                                 "\\begin{document}\n"
                                 "\\begin{figure}[h]\n"
                                 "Boxed\n"
                                 "\\caption{Alpha words\\newline Omega words}\n"
                                 "\\end{figure}\n"
                                 "\\end{document}\n";
    CliPreviewItems items;
    positioned(s_text, &items);
    // The label reads "Figure 1." and the text starts after it. The second line starts under the text, and the
    // label has nothing under it. The caption is \small, 9pt in the 10pt class
    CliPreviewItem label = {0};
    CliPreviewItem number = {0};
    CliPreviewItem alpha = {0};
    CliPreviewItem omega = {0};
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "Figure", &label));
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "1.", &number));
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "Alpha", &alpha));
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "Omega", &omega));
    TEST_ASSERT_EQUAL_INT(baseline_of(&label), baseline_of(&alpha));
    TEST_ASSERT_TRUE(label.x < alpha.x);
    TEST_ASSERT_TRUE(baseline_of(&alpha) < baseline_of(&omega));
    TEST_ASSERT_INT_WITHIN(10, alpha.x, omega.x);
    TEST_ASSERT_EQUAL_UINT(900u, alpha.size);
    TEST_ASSERT_EQUAL_UINT(900u, label.size);
    released(&items);
}

void test_a_tall_delimiter_is_built_of_its_pieces_and_a_big_one_takes_a_larger_size(void)
{
    static const char s_text[] =
        "\\[ \\left( \\begin{matrix} a \\\\ b \\\\ c \\\\ d \\\\ e \\\\ f \\\\ g \\end{matrix} "
        "\\right) \\]\n"
        "Then $(x)$ and $\\Big( y \\Big)$.\n";
    CliPreviewItems items;
    positioned(s_text, &items);
    // The tall pair is a top, an extender and a bottom of each side. The top and the bottom stand in one column, the
    // top above the bottom
    CliPreviewItem top = {0};
    CliPreviewItem bottom = {0};
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "\xe2\x8e\x9b", &top));
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "\xe2\x8e\x9d", &bottom));
    TEST_ASSERT_TRUE(runs_reading(&items, "\xe2\x8e\x9c", EMBED_NULL) >= 1u);
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "\xe2\x8e\x9e", EMBED_NULL));
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "\xe2\x8e\xa0", EMBED_NULL));
    TEST_ASSERT_INT_WITHIN(10, top.x, bottom.x);
    TEST_ASSERT_TRUE(baseline_of(&top) < baseline_of(&bottom));
    // a parenthesis of the text keeps its own glyph, and \Big takes a size of its own
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "(\xf0\x9d\x91\xa5)", EMBED_NULL));
    TEST_ASSERT_EQUAL_UINT(0u, runs_reading(&items, "(\xf0\x9d\x91\xa6)", EMBED_NULL));
    released(&items);
}

void test_a_radical_starts_its_rule_at_its_advance_and_raises_its_degree(void)
{
    static const char s_text[] = "Let $\\sqrt[3]{y}$ hold.\n";
    CliPreviewItems items;
    positioned(s_text, &items);
    CliPreviewItem sign = {0};
    CliPreviewItem degree = {0};
    CliPreviewItem body = {0};
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "\xe2\x88\x9a", &sign));
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "3", &degree));
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "\xf0\x9d\x91\xa6", &body));
    // the rule over the body starts where the glyph's advance ends, and the body starts there too
    unsigned int rules = 0u;
    for (unsigned int at = 0u; at < items.items; at += 1u)
    {
        const CliPreviewItem item = item_of(&items, at);
        rules += ((item.type == CLI_PREVIEW_ITEM_RULE) && (item.x >= sign.x + sign.width - 10) &&
                  (item.x <= sign.x + sign.width + 10))
                     ? 1u
                     : 0u;
    }
    TEST_ASSERT_EQUAL_UINT(1u, rules);
    TEST_ASSERT_INT_WITHIN(10, sign.x + sign.width, body.x);
    // the degree sits over the tick of the glyph, above the body's baseline
    TEST_ASSERT_TRUE(degree.x < sign.x + (sign.width / 2));
    TEST_ASSERT_TRUE(baseline_of(&degree) < baseline_of(&body));
    released(&items);
}

void test_a_superscript_goes_past_the_italic_correction_and_a_subscript_does_not(void)
{
    static const char s_text[] = "Let $f^2_3$ hold.\n";
    CliPreviewItems items;
    positioned(s_text, &items);
    CliPreviewItem base = {0};
    CliPreviewItem sup = {0};
    CliPreviewItem sub = {0};
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "\xf0\x9d\x91\x93", &base));
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "2", &sup));
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "3", &sub));
    TEST_ASSERT_TRUE(sup.x > sub.x);
    TEST_ASSERT_TRUE(baseline_of(&sup) < baseline_of(&base));
    TEST_ASSERT_TRUE(baseline_of(&sub) > baseline_of(&base));
    // the scripts are at the script size, 7pt of the 10pt text
    TEST_ASSERT_TRUE(sup.size < base.size);
    released(&items);
}

void test_an_infix_fraction_takes_the_group_before_it_over_the_group_after_it(void)
{
    static const char s_text[] = "Let ${n \\atop k}$ and ${a+b \\over c}$ and ${p \\choose q}$ and "
                                 "$\\genfrac{[}{]}{0pt}{}{u}{v}$ hold.\n";
    CliPreviewItems items;
    positioned(s_text, &items);
    // \atop sets one part over the other with no rule, and \over draws the rule
    CliPreviewItem top = {0};
    CliPreviewItem bottom = {0};
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "\xf0\x9d\x91\x9b", &top));
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "\xf0\x9d\x91\x98", &bottom));
    TEST_ASSERT_TRUE(baseline_of(&top) < baseline_of(&bottom));
    TEST_ASSERT_EQUAL_UINT(1u, items_of(&items, CLI_PREVIEW_ITEM_RULE));
    // \choose sets its parts between parentheses, and \genfrac between its own delimiters
    TEST_ASSERT_EQUAL_UINT(1u, items_reading(&items, "("));
    TEST_ASSERT_EQUAL_UINT(1u, items_reading(&items, ")"));
    TEST_ASSERT_EQUAL_UINT(1u, items_reading(&items, "["));
    TEST_ASSERT_EQUAL_UINT(1u, items_reading(&items, "]"));
    CliPreviewItem upper = {0};
    CliPreviewItem lower = {0};
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "\xf0\x9d\x91\xa2", &upper));
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "\xf0\x9d\x91\xa3", &lower));
    TEST_ASSERT_TRUE(baseline_of(&upper) < baseline_of(&lower));
    released(&items);
}

void test_a_brace_and_an_arrow_of_amsmath_grow_across_their_texts(void)
{
    static const char s_text[] = "\\[ \\overbrace{a+b+c}^{n} \\quad p \\xrightarrow{abc} q \\]\n";
    CliPreviewItems items;
    positioned(s_text, &items);
    CliPreviewItem first = {0};
    CliPreviewItem last = {0};
    CliPreviewItem over = {0};
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "\xf0\x9d\x91\x8e", &first));
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "\xf0\x9d\x91\x90", &last));
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "\xf0\x9d\x91\x9b", &over));
    // the text over the brace stands above it, between the ends of the base
    TEST_ASSERT_TRUE(baseline_of(&over) + (int)first.size < baseline_of(&first));
    TEST_ASSERT_TRUE(over.x > first.x);
    TEST_ASSERT_TRUE(over.x + over.width < last.x + last.width);
    // the arrow's text stands above the arrow between its two operands, and the arrow is as wide as the text
    CliPreviewItem from = {0};
    CliPreviewItem to = {0};
    CliPreviewItem label = {0};
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "\xf0\x9d\x91\x9d", &from));
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "\xf0\x9d\x91\x9e", &to));
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "\xf0\x9d\x91\x8e\xf0\x9d\x91\x8f\xf0\x9d\x91\x90", &label));
    TEST_ASSERT_TRUE(baseline_of(&label) < baseline_of(&from));
    TEST_ASSERT_TRUE(label.x > from.x + from.width);
    TEST_ASSERT_TRUE(label.x + label.width < to.x);
    int left = to.x;
    int right = from.x + from.width;
    for (unsigned int at = 0u; at < items.items; at += 1u)
    {
        const CliPreviewItem item = item_of(&items, at);
        if ((item.type == CLI_PREVIEW_ITEM_TEXT) && (baseline_of(&item) == baseline_of(&from)) &&
            (item.x >= from.x + from.width) && (item.x + item.width <= to.x))
        {
            left = (item.x < left) ? item.x : left;
            right = (item.x + item.width > right) ? item.x + item.width : right;
        }
    }
    TEST_ASSERT_TRUE(right - left >= label.width);
    released(&items);
}

// The plugin of the text names the faces. The math face of the tex plugin is the file of the tree, and the faces stay
// chosen while the plugin names the same files
void test_the_plugin_names_the_faces_and_they_stay_while_it_names_the_same(void)
{
    static const char s_text[] = "a $x$\n";
    CliPreviewItems items;
    positioned(s_text, &items);
    released(&items);
    const unsigned int changes = latex_faces_changes();
    const char *const math = latex_file_path(LATEX_FILE_MATH);
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = math, .cap = PATH_MAX_LEN});
    const unsigned long long ending = EMBED_SIZEOF(LATEX_MATH_FACE_PATH) - 1ULL;
    TEST_ASSERT_TRUE(length > ending);
    TEST_ASSERT_EQUAL_INT(0, memor.cmp(&(MemoriaCfg){.src = math + (length - ending),
                                                     .other = LATEX_MATH_FACE_PATH,
                                                     .bytes = (embed_word)ending}));
    positioned(s_text, &items);
    released(&items);
    TEST_ASSERT_EQUAL_UINT(changes, latex_faces_changes());
}

// The size and the baselineskip of the two paragraphs One and Two of `text`, into `size_out` and `apart_out`
static void paragraphs_measured(const char *text, unsigned int *size_out, int *apart_out)
{
    CliPreviewItems items;
    positioned(text, &items);
    CliPreviewItem one = {0};
    CliPreviewItem two = {0};
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "One.", &one));
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "Two.", &two));
    *size_out = one.size;
    *apart_out = baseline_of(&two) - baseline_of(&one);
    released(&items);
}

// The plugin's class texts declare the size options. The class's option runs, and a package's option takes the size
// of the class through \ifcase\@ptsize. A class of KOMA-Script takes 11pt where no option names a size
void test_the_options_of_a_class_and_a_package_run_their_code_from_the_plugin(void)
{
    unsigned int size = 0u;
    int apart = 0;
    // 11pt sets 10.95pt type on a baselineskip of 13.6pt, and setspace stretches it by 1.213 for one and a half
    paragraphs_measured("\\documentclass[11pt]{article}\n"
                        "\\usepackage[onehalfspacing]{setspace}\n"
                        "\\begin{document}\n"
                        "One.\n"
                        "\n"
                        "Two.\n"
                        "\\end{document}\n",
                        &size, &apart);
    TEST_ASSERT_EQUAL_UINT(1095u, size);
    TEST_ASSERT_INT_WITHIN(10, 1650, apart);
    paragraphs_measured("\\documentclass{scrartcl}\n"
                        "\\begin{document}\n"
                        "One.\n"
                        "\n"
                        "Two.\n"
                        "\\end{document}\n",
                        &size, &apart);
    TEST_ASSERT_EQUAL_UINT(1095u, size);
    TEST_ASSERT_INT_WITHIN(10, 1360, apart);
    // the KOMA-Script key fontsize=12pt runs the 12pt option, whose baselineskip is 14.5pt
    paragraphs_measured("\\documentclass[fontsize=12pt]{scrartcl}\n"
                        "\\begin{document}\n"
                        "One.\n"
                        "\n"
                        "Two.\n"
                        "\\end{document}\n",
                        &size, &apart);
    TEST_ASSERT_EQUAL_UINT(1200u, size);
    TEST_ASSERT_INT_WITHIN(10, 1450, apart);
}

// The last baseline of the text on the first page of a class with the options `options`, and the baseline of its
// footnote. The text block holds 505pt, no whole count of its lines, and `foot` is the command that sets its foot
static void page_foot_measured(const char *options, const char *foot, int *text_out, int *note_out)
{
    char text[8192];
    VerbaLinea line = {.out = text, .capacity = EMBED_SIZEOF(text)};
    mmgr_line_put(&line, "\\documentclass[");
    mmgr_line_put(&line, options);
    mmgr_line_put(&line, "]{article}\n\\setlength{\\textheight}{505pt}\n");
    mmgr_line_put(&line, foot);
    mmgr_line_put(&line, "\n\\begin{document}\nFirst\\footnote{Footnoted} paragraph.\n\n" PAGE_TEN PAGE_TEN PAGE_TEN
                             PAGE_TEN PAGE_TEN PAGE_TEN "\\end{document}\n");
    TEST_ASSERT_TRUE(mmgr_line_finish(&line) != 0ULL);
    CliPreviewItems items;
    positioned(text, &items);
    TEST_ASSERT_EQUAL_UINT(2u, items.pages);
    CliPreviewItem note = {0};
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "Footnoted", &note));
    *note_out = baseline_of(&note);
    *text_out = 0;
    for (unsigned int at = 0u; at < items.items; at += 1u)
    {
        const CliPreviewItem item = item_of(&items, at);
        const int held = (item.type == CLI_PREVIEW_ITEM_TEXT) && (item.length >= 7u) &&
                         text_reads(&items, item.text, 7u, "Another") && (baseline_of(&item) < PAGE_PITCH);
        *text_out = (held && (baseline_of(&item) > *text_out)) ? baseline_of(&item) : *text_out;
    }
    released(&items);
}

void test_a_flush_page_ends_at_its_foot_and_a_ragged_page_keeps_its_footnote_under_its_text(void)
{
    if (!serif_measured())
    {
        TEST_IGNORE_MESSAGE("no Linux Libertine on this machine");
    }
    const int foot = 1200 + 12527 + 50500;
    int text = 0;
    int note = 0;
    // Two sides leave \flushbottom. The footnote's last baseline is at the foot, and the spaces between the paragraphs
    // stretch to it with \skip\footins
    page_foot_measured("twoside", "", &text, &note);
    TEST_ASSERT_INT_WITHIN(10, foot, note);
    // One side sets \raggedbottom. The footnote's baseline is \skip\footins of 9pt and \footnotesep of 6.65pt under the
    // depth of the last line, less than 3pt. The page ends above its foot
    int ragged_text = 0;
    int ragged_note = 0;
    page_foot_measured("oneside", "", &ragged_text, &ragged_note);
    TEST_ASSERT_INT_WITHIN(150, 1565 + 150, ragged_note - ragged_text);
    TEST_ASSERT_TRUE(ragged_note < foot - 10);
    TEST_ASSERT_TRUE(ragged_text < text);
    // each command sets its foot over the class's
    int other_text = 0;
    int other_note = 0;
    page_foot_measured("twoside", "\\raggedbottom", &other_text, &other_note);
    TEST_ASSERT_INT_WITHIN(1, ragged_text, other_text);
    TEST_ASSERT_INT_WITHIN(1, ragged_note, other_note);
    page_foot_measured("oneside", "\\flushbottom", &other_text, &other_note);
    TEST_ASSERT_INT_WITHIN(1, text, other_text);
    TEST_ASSERT_INT_WITHIN(1, note, other_note);
}

// the height of an x of the run Mono of `text`, in thousandths of the type's size of 10pt
static int mono_x_height(const char *text)
{
    CliPreviewItems items;
    positioned(text, &items);
    CliPreviewItem mono = {0};
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "Mono", &mono));
    int top = 0;
    int foot = 0;
    latex_file_ink(latex_file_of(mono.face, 0u), 'x', 1000u, &top, &foot);
    released(&items);
    TEST_ASSERT_TRUE(top > 0);
    // a height in millionths of an em, below a million, times a size of a thousand
    return (int)(((long long)top * mono.size) / 1000000LL);
}

void test_matchlowercase_gives_a_family_the_ex_of_the_font_at_the_declaration(void)
{
    // LaTeX's own font has an ex of 0.430em. The package classicthesis loads titlesec in another font, and leaves the
    // ex of the text as it was
    TEST_ASSERT_INT_WITHIN(2, 430,
                           mono_x_height("\\documentclass{article}\n"
                                         "\\usepackage{fontspec}\n"
                                         "\\setmonofont{DejaVuSansMono}[Scale=MatchLowercase]\n"
                                         "\\begin{document}\n"
                                         "Text \\texttt{Mono} text.\n"
                                         "\\end{document}\n"));
    TEST_ASSERT_INT_WITHIN(2, 430,
                           mono_x_height("\\documentclass{article}\n"
                                         "\\usepackage{fontspec}\n"
                                         "\\usepackage{classicthesis}\n"
                                         "\\setmonofont{DejaVuSansMono}[Scale=MatchLowercase]\n"
                                         "\\begin{document}\n"
                                         "Text \\texttt{Mono} text.\n"
                                         "\\end{document}\n"));
}

// How many lines of `text`, set `width` wide, end in the run `ending` with a line under them. The runs of a kerned word
// count as one
static unsigned int lines_ending(const char *width, const char *text, const char *ending)
{
    char whole[2048];
    VerbaLinea line = {.out = whole, .capacity = EMBED_SIZEOF(whole)};
    mmgr_line_put(&line, "\\documentclass{article}\n\\setlength{\\textwidth}{");
    mmgr_line_put(&line, width);
    mmgr_line_put(&line, "}\n\\begin{document}\n\\noindent ");
    mmgr_line_put(&line, text);
    mmgr_line_put(&line, "\n\\end{document}\n");
    TEST_ASSERT_TRUE(mmgr_line_finish(&line) != 0ULL);
    CliPreviewItems items;
    positioned(whole, &items);
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < items.items; at += 1u)
    {
        CliPreviewItem run = {0};
        if (!run_joined(&items, at, ending, &run))
        {
            continue;
        }
        int rightmost = 1;
        int under = 0;
        for (unsigned int other = 0u; other < items.items; other += 1u)
        {
            const CliPreviewItem beside = item_of(&items, other);
            const int text_run = beside.type == CLI_PREVIEW_ITEM_TEXT;
            rightmost = rightmost &&
                        !(text_run && (baseline_of(&beside) == baseline_of(&run)) && (beside.x >= run.x + run.width));
            under = under || (text_run && (baseline_of(&beside) > baseline_of(&run)));
        }
        count += (rightmost && under) ? 1u : 0u;
    }
    released(&items);
    return count;
}

// The count of the widths of a narrow column at which a line of `text` ends in `ending`. The font of the page sets the
// width of each word, thus the case names no width of its own
static unsigned int widths_ending(const char *text, const char *ending)
{
    static const char *const s_widths[] = {"54pt", "58pt", "62pt", "66pt", "70pt",  "74pt",  "78pt",  "82pt",
                                           "86pt", "90pt", "94pt", "98pt", "102pt", "106pt", "110pt", "114pt"};
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < EMBED_SIZEOF(s_widths) / EMBED_SIZEOF(s_widths[0]); at += 1u)
    {
        count += (lines_ending(s_widths[at], text, ending) != 0u) ? 1u : 0u;
    }
    return count;
}

void test_a_line_that_no_space_fills_breaks_a_word_where_tex_hyphenates_it(void)
{
    static const char s_text[] = "We take the representation of it.";
    // the patterns give rep-re-sen-ta-tion, and a line breaks at no other place in the word
    TEST_ASSERT_TRUE(widths_ending(s_text, "represen-") > 0u);
    TEST_ASSERT_EQUAL_UINT(0u, widths_ending(s_text, "repres-"));
    TEST_ASSERT_EQUAL_UINT(0u, widths_ending(s_text, "represent-"));
    // the break goes inside the ligature of the two f, and each f goes on its own line
    TEST_ASSERT_TRUE(widths_ending("Each one is different from it.", "dif-") > 0u);
    // the first word of a paragraph has no glue before it, and TeX does not hyphenate it
    TEST_ASSERT_EQUAL_UINT(0u, widths_ending("Representation of it.", "Represen-"));
}

void test_a_line_breaks_after_a_hyphen_of_the_text_and_adds_none(void)
{
    static const char s_text[] = "It is a big and well-known one of them.";
    TEST_ASSERT_TRUE(widths_ending(s_text, "well-") > 0u);
    TEST_ASSERT_EQUAL_UINT(0u, widths_ending(s_text, "well--"));
}

// the space between the baselines of `upper` and `lower` in the document of `options` whose lists `text` writes
static int list_rows_apart(const char *options, const char *upper, const char *lower)
{
    static const char s_text[] =
        "\\begin{document}\nBefore\n\n"
        "\\begin{itemize}\n\\item Alpha\n\n\\begin{itemize}\n\\item Bravo\n\\item Charlie\n\n"
        "Delta\n\\begin{itemize}\n\\item Echo\n\\item Foxtrot\n\\end{itemize}\n\\end{itemize}\n"
        "\\item Golf\n\\end{itemize}\n\nAfter\n\\end{document}\n";
    char whole[2048];
    VerbaLinea line = {.out = whole, .capacity = EMBED_SIZEOF(whole)};
    mmgr_line_put(&line, "\\documentclass");
    mmgr_line_put(&line, options);
    mmgr_line_put(&line, "\n");
    mmgr_line_put(&line, s_text);
    TEST_ASSERT_TRUE(mmgr_line_finish(&line) != 0ULL);
    CliPreviewItems items;
    positioned(whole, &items);
    const int apart = rows_apart(&items, upper, lower);
    released(&items);
    return apart;
}

void test_a_list_takes_the_spaces_that_its_class_gives_its_depth(void)
{
    // A KOMA class at 11pt has a baselineskip of 13.6pt, and its parsep is 4.5pt at each depth. A list outside a
    // paragraph adds the partopsep, which is 3pt, and 1pt from the third depth
    static const char s_koma[] = "[11pt]{scrbook}";
    TEST_ASSERT_INT_WITHIN(2, 1360 + 900 + 300, list_rows_apart(s_koma, "Before", "Alpha"));
    TEST_ASSERT_INT_WITHIN(2, 1360 + 300 + 450, list_rows_apart(s_koma, "Alpha", "Bravo"));
    TEST_ASSERT_INT_WITHIN(2, 1360 + 450, list_rows_apart(s_koma, "Bravo", "Charlie"));
    TEST_ASSERT_INT_WITHIN(2, 1360 + 450, list_rows_apart(s_koma, "Charlie", "Delta"));
    TEST_ASSERT_INT_WITHIN(2, 1360 + 450, list_rows_apart(s_koma, "Delta", "Echo"));
    TEST_ASSERT_INT_WITHIN(2, 1360 + 450, list_rows_apart(s_koma, "Echo", "Foxtrot"));
    TEST_ASSERT_INT_WITHIN(2, 1360 + 900, list_rows_apart(s_koma, "Foxtrot", "Golf"));
    TEST_ASSERT_INT_WITHIN(2, 1360 + 900 + 300, list_rows_apart(s_koma, "Golf", "After"));
    // The article class at 10pt has a baselineskip of 12pt. Its second depth has a topsep of 4pt, and a parsep and an
    // itemsep of 2pt. Its third depth has a topsep of 2pt, and no parsep
    static const char s_article[] = "{article}";
    TEST_ASSERT_INT_WITHIN(2, 1200 + 400 + 200 + 400, list_rows_apart(s_article, "Alpha", "Bravo"));
    TEST_ASSERT_INT_WITHIN(2, 1200 + 400, list_rows_apart(s_article, "Bravo", "Charlie"));
    TEST_ASSERT_INT_WITHIN(2, 1200 + 200, list_rows_apart(s_article, "Charlie", "Delta"));
    TEST_ASSERT_INT_WITHIN(2, 1200 + 200 + 200, list_rows_apart(s_article, "Delta", "Echo"));
    TEST_ASSERT_INT_WITHIN(2, 1200 + 200, list_rows_apart(s_article, "Echo", "Foxtrot"));
}

void test_a_paragraph_after_a_list_takes_its_indent_after_a_blank_line_alone(void)
{
    CliPreviewItems items;
    positioned("\\documentclass{article}\n\\begin{document}\nBefore\n\\begin{itemize}\n\\item One\n\\end{itemize}\n"
               "Joined\n\\begin{itemize}\n\\item Two\n\\end{itemize}\n\nParted\n\\end{document}\n",
               &items);
    CliPreviewItem before = {0};
    CliPreviewItem joined = {0};
    CliPreviewItem parted = {0};
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "Before", &before));
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "Joined", &joined));
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "Parted", &parted));
    released(&items);
    TEST_ASSERT_INT_WITHIN(2, before.x - 1500, joined.x);
    TEST_ASSERT_INT_WITHIN(2, before.x, parted.x);
}

// the space between the head's baseline and the first row's in a table of booktabs under the packages `packages`
static int table_head_apart(const char *packages)
{
    char whole[1024];
    VerbaLinea line = {.out = whole, .capacity = EMBED_SIZEOF(whole)};
    mmgr_line_put(&line, "\\documentclass{article}\n");
    mmgr_line_put(&line, packages);
    mmgr_line_put(&line, "\\begin{document}\n\\begin{tabular}{ll}\n\\toprule\nName & Meaning \\\\\n\\midrule\n"
                         "Key & Value \\\\\n\\bottomrule\n\\end{tabular}\n\\end{document}\n");
    TEST_ASSERT_TRUE(mmgr_line_finish(&line) != 0ULL);
    CliPreviewItems items;
    positioned(whole, &items);
    const int apart = rows_apart(&items, "Name", "Key");
    released(&items);
    return apart;
}

void test_the_rules_of_booktabs_take_the_ex_of_the_font_that_loads_the_package(void)
{
    // A row has a baselineskip of 12pt. The seps are 0.4ex and 0.65ex, and the rule is 0.5pt thick. The ex of LaTeX's
    // own font is 4.30pt at 10pt. The package classicthesis spreads the lines by 1.05, and loads booktabs in a font
    // whose ex is 4.69pt. A later load of booktabs changes nothing
    TEST_ASSERT_INT_WITHIN(2, 1200 + 50 + 452, table_head_apart("\\usepackage{booktabs}\n"));
    TEST_ASSERT_INT_WITHIN(2, 1260 + 50 + 492, table_head_apart("\\usepackage{classicthesis}\n"));
    TEST_ASSERT_INT_WITHIN(2, 1260 + 50 + 492,
                           table_head_apart("\\usepackage{classicthesis}\n\\usepackage{booktabs}\n"));
}

void test_small_capitals_take_the_glyphs_that_the_font_has_for_them(void)
{
    CliPreviewItems items;
    positioned("\\documentclass{article}\n\\pagestyle{empty}\n\\begin{document}\n\\textsc{nnnn}\n"
               "\\end{document}\n",
               &items);
    TEST_ASSERT_EQUAL_UINT(1u, items_of(&items, CLI_PREVIEW_ITEM_TEXT));
    CliPreviewItem run = {0};
    for (unsigned int at = 0u; at < items.items; at += 1u)
    {
        const CliPreviewItem item = item_of(&items, at);
        run = (item.type == CLI_PREVIEW_ITEM_TEXT) ? item : run;
    }
    released(&items);
    // a font with no smcp feature shows a capital at four fifths of the size
    const unsigned int file = latex_file_of(run.face, 0u);
    const unsigned int small = latex_file_smallcap(file, 'n');
    int advance = 0;
    TEST_ASSERT_TRUE(latex_file_advance(file, (small != 'n') ? small : 'N', (small != 'n') ? 1000u : 800u, &advance));
    TEST_ASSERT_INT_WITHIN(2, (4 * advance) / 1000, run.width);
    // the small capital and the old style figure read back as the letter and the figure that they stand for
    TEST_ASSERT_EQUAL_UINT('n', latex_file_plain(file, small));
    TEST_ASSERT_EQUAL_UINT('7', latex_file_plain(file, latex_file_oldstyle(file, '7')));
    TEST_ASSERT_EQUAL_UINT('A', latex_file_plain(file, 'A'));
}

void test_maketitle_and_the_abstract_stand_where_the_article_class_puts_them(void)
{
    CliPreviewItems items;
    positioned("\\documentclass{article}\n\\begin{document}\nTop\n\\end{document}\n", &items);
    CliPreviewItem top = {0};
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "Top", &top));
    released(&items);
    positioned("\\documentclass{article}\n\\title{Title}\n\\author{Author \\\\ Second}\n\\date{Moment}\n"
               "\\begin{document}\n\\maketitle\n\\begin{abstract}\nWords\n\\end{abstract}\n\\end{document}\n",
               &items);
    CliPreviewItem title = {0};
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "Title", &title));
    // The page has an empty line on its first baseline. The title is 2em and its own baselineskip of 22pt under that
    TEST_ASSERT_INT_WITHIN(2, 2000 + 2200, baseline_of(&title) - baseline_of(&top));
    // The first author is 1.5em and a baselineskip of 14pt under the title, and each row has the height of its strut
    TEST_ASSERT_INT_WITHIN(2, 1500 + 1400, rows_apart(&items, "Title", "Author"));
    TEST_ASSERT_INT_WITHIN(2, 1400, rows_apart(&items, "Author", "Second"));
    // The strut is 4.2pt deep. The date is 1em and a \lineskip of 1pt under it, and a capital is about 8pt high
    TEST_ASSERT_INT_WITHIN(100, 420 + 1000 + 100 + 800, rows_apart(&items, "Second", "Moment"));
    // the center environment ends with 10pt, then 1.5em, and the abstract has a baselineskip of 11pt
    TEST_ASSERT_INT_WITHIN(2, 1000 + 1500 + 1100, rows_apart(&items, "Moment", "Abstract"));
    // the center environment ends with 10pt less half an em of 9pt
    TEST_ASSERT_INT_WITHIN(2, 1100 + 1000 - 450, rows_apart(&items, "Abstract", "Words"));
    released(&items);
}

void test_a_title_with_no_date_takes_the_date_of_the_clock(void)
{
    static const char s_text[] =
        "\\documentclass{article}\n\\title{Title}\n%s\\begin{document}\n\\maketitle\n\\end{document}\n";
    PlatformCalendar now = {0};
    TEST_ASSERT_TRUE(platform_calendar_read(&now) != 0);
    char year[8];
    VerbaLinea line = {.out = year, .capacity = EMBED_SIZEOF(year)};
    mmgr_line_decimal(&line, now.year, 1u);
    TEST_ASSERT_TRUE(mmgr_line_finish(&line) != 0ULL);
    static const char *const s_dates[3] = {"", "\\date{\\today}\n", "\\date{}\n"};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        char whole[256];
        line = (VerbaLinea){.out = whole, .capacity = EMBED_SIZEOF(whole)};
        const unsigned long long before =
            (unsigned long long)(cellul.chr(
                                     &(CatenaFinitaCfg){.src = s_text, .cap = EMBED_SIZEOF(s_text), .byte = '%'}) -
                                 s_text);
        (void)mmgr_line_put_n(&line, s_text, before);
        mmgr_line_put(&line, s_dates[at]);
        mmgr_line_put(&line, s_text + before + 2u);
        TEST_ASSERT_TRUE(mmgr_line_finish(&line) != 0ULL);
        CliPreviewItems items;
        positioned(whole, &items);
        TEST_ASSERT_EQUAL_UINT((at < 2u) ? 1u : 0u, runs_reading(&items, year, EMBED_NULL));
        released(&items);
    }
}

// The space from the first letter of the text of the command `command` to its last, for two letters n. The advance of
// the capital goes into `advance_out`
static int letters_apart(const char *command, unsigned int *advance_out)
{
    char whole[512];
    VerbaLinea line = {.out = whole, .capacity = EMBED_SIZEOF(whole)};
    mmgr_line_put(&line,
                  "\\documentclass{article}\n\\usepackage{classicthesis}\n\\pagestyle{empty}\n\\begin{document}\n");
    mmgr_line_put(&line, command);
    mmgr_line_put(&line, "{nn}\n\\end{document}\n");
    TEST_ASSERT_TRUE(mmgr_line_finish(&line) != 0ULL);
    CliPreviewItems items;
    positioned(whole, &items);
    CliPreviewItem letter[2] = {{0}, {0}};
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < items.items; at += 1u)
    {
        const CliPreviewItem item = item_of(&items, at);
        if ((item.type == CLI_PREVIEW_ITEM_TEXT) && (count < 2u))
        {
            letter[count] = item;
            count += 1u;
        }
    }
    released(&items);
    TEST_ASSERT_EQUAL_UINT(2u, count);
    int advance = 0;
    const unsigned int file = latex_file_of(letter[0].face, 0u);
    TEST_ASSERT_TRUE(latex_file_advance(file, 'N', 1000u, &advance));
    // the font can kern the pair
    advance += latex_file_kern(file, 'N', 'N', 1000u);
    *advance_out = (unsigned int)(advance / 1000);
    return letter[1].x - letter[0].x;
}

void test_the_capitals_of_classicthesis_stand_apart_as_xetex_spaces_them(void)
{
    // the capitals take 0.18em, thus 1.8pt at 10pt, after the advance of the letter
    unsigned int advance = 0u;
    const int apart = letters_apart("\\spacedallcaps", &advance);
    TEST_ASSERT_INT_WITHIN(3, (int)advance + 180, apart);
}

void test_a_package_takes_the_options_that_the_text_passes_to_it_and_then_its_own(void)
{
    CliPreviewItems items;
    positioned("\\documentclass{article}\n"
               "\\newcommand\\side{2in}\n"
               "\\PassOptionsToPackage{top=2in,left=3in}{geometry}\n"
               "\\usepackage[left=\\side,\n"
               "  right=1in]{geometry}\n"
               "\\begin{document}\n"
               "\\noindent One.\n"
               "\\end{document}\n",
               &items);
    CliPreviewItem one = {0};
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "One.", &one));
    // the later of the two left margins wins, and the text passes the top
    TEST_ASSERT_INT_WITHIN(10, 14454, one.x);
    TEST_ASSERT_INT_WITHIN(10, 1200 + 14454 + 1000, baseline_of(&one));
    released(&items);
}

// The page number of a page of classicthesis under the class `name`, from the left of a text block 300pt wide. `edge`
// is 0 for the middle of the number and 1 for its right end. The ink of a link on the page goes into `ink_out`
static int thesis_number_at(const char *name, int edge, unsigned int *ink_out)
{
    char whole[512];
    VerbaLinea line = {.out = whole, .capacity = EMBED_SIZEOF(whole)};
    mmgr_line_put(&line, "\\documentclass{");
    mmgr_line_put(&line, name);
    mmgr_line_put(&line, "}\n\\usepackage{classicthesis}\n\\areaset{300pt}{500pt}\n\\begin{document}\n"
                         "\\noindent One. \\href{https://example.org}{Link}\n\\end{document}\n");
    TEST_ASSERT_TRUE(mmgr_line_finish(&line) != 0ULL);
    CliPreviewItems items;
    positioned(whole, &items);
    CliPreviewItem one = {0};
    CliPreviewItem link = {0};
    CliPreviewItem number = {0};
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "One.", &one));
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "Link", &link));
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "1", &number));
    *ink_out = link.role;
    released(&items);
    return number.x + ((edge != 0) ? number.width : (number.width / 2)) - one.x;
}

void test_classicthesis_sets_its_links_and_under_koma_its_page_number_at_the_outer_edge(void)
{
    unsigned int ink = 0u;
    TEST_ASSERT_INT_WITHIN(20, 15000, thesis_number_at("article", 0, &ink));
    TEST_ASSERT_EQUAL_HEX32(CLI_PREVIEW_ROLE_INK | 0x990000u, ink);
    TEST_ASSERT_INT_WITHIN(20, 30000, thesis_number_at("scrartcl", 1, &ink));
    TEST_ASSERT_INT_WITHIN(20, 30000, thesis_number_at("scrreprt", 1, &ink));
}

void test_an_entry_of_the_contents_breaks_its_lines_as_a_paragraph(void)
{
    // each width sets the entry once in the contents and the title once in its heading, and no line parts "(R8)"
    static const char *const s_widths[] = {"100pt", "106pt", "112pt", "118pt", "124pt", "130pt", "136pt", "142pt",
                                           "148pt", "154pt", "160pt", "166pt", "172pt", "178pt", "184pt", "190pt"};
    unsigned int lines = 0u;
    for (unsigned int at = 0u; at < EMBED_SIZEOF(s_widths) / EMBED_SIZEOF(s_widths[0]); at += 1u)
    {
        char whole[512];
        VerbaLinea line = {.out = whole, .capacity = EMBED_SIZEOF(whole)};
        mmgr_line_put(&line, "\\documentclass{article}\n\\setlength{\\textwidth}{");
        mmgr_line_put(&line, s_widths[at]);
        mmgr_line_put(&line, "}\n\\begin{document}\n\\tableofcontents\n\\newpage\n"
                             "\\section{Samples in one lattice (R8)}\n\\end{document}\n");
        TEST_ASSERT_TRUE(mmgr_line_finish(&line) != 0ULL);
        CliPreviewItems items;
        positioned(whole, &items);
        TEST_ASSERT_EQUAL_UINT(2u, runs_reading(&items, "(R8)", EMBED_NULL));
        lines += (runs_reading(&items, ".", EMBED_NULL) != 0u) ? 1u : 0u;
        released(&items);
    }
    TEST_ASSERT_TRUE(lines > 0u);
}

void test_a_text_sets_its_monospace_in_the_family_that_it_names(void)
{
    // the files that fontspec builds from the name, its extension and its patterns
    CliPreviewItems items;
    positioned("\\documentclass{article}\n\\usepackage{fontspec}\n\\setmonofont{DejaVuSansMono}[\nExtension=.ttf,\n"
               "UprightFont=*,\nBoldFont=*-Bold,\n]\n\\begin{document}\n\\texttt{Mono}\n\\end{document}\n",
               &items);
    released(&items);
    const char *const named = latex_file_path(LATEX_FILE_CODE);
    const int there =
        cellul.find(&(CatenaFinitaCfg){.src = named, .cap = 1024u, .other = "DejaVuSansMono.ttf"}) != EMBED_NULL;
    char kept[1024];
    memor.cpy(&(MemoriaCfg){.dst = kept, .src = named, .bytes = EMBED_SIZEOF(kept)});
    kept[EMBED_SIZEOF(kept) - 1u] = '\0';
    // a name that no file has leaves the family of the plugin, and a text that names none has it too
    positioned("\\documentclass{article}\n\\usepackage{fontspec}\n\\setmonofont{NoSuchFamily}[Extension=.ttf]\n"
               "\\begin{document}\n\\texttt{Mono}\n\\end{document}\n",
               &items);
    released(&items);
    char absent[1024];
    memor.cpy(&(MemoriaCfg){.dst = absent, .src = latex_file_path(LATEX_FILE_CODE), .bytes = EMBED_SIZEOF(absent)});
    absent[EMBED_SIZEOF(absent) - 1u] = '\0';
    positioned("\\documentclass{article}\n\\begin{document}\n\\texttt{Mono}\n\\end{document}\n", &items);
    released(&items);
    TEST_ASSERT_EQUAL_STRING(absent, latex_file_path(LATEX_FILE_CODE));
    if (!there)
    {
        // a system without the family sets the text in the plugin's
        TEST_ASSERT_EQUAL_STRING(absent, kept);
    }
}

void test_a_long_table_keeps_its_head_and_its_first_row_on_one_page(void)
{
    // The text above moves the table through the foot of the page. The top rule, the head and the first row stay on one
    // page at each place of the table
    static const char *const s_spaces[] = {"464pt", "468pt", "472pt", "476pt", "480pt", "484pt",
                                           "488pt", "492pt", "496pt", "500pt", "504pt", "508pt"};
    unsigned int pages = 0u;
    for (unsigned int at = 0u; at < EMBED_SIZEOF(s_spaces) / EMBED_SIZEOF(s_spaces[0]); at += 1u)
    {
        char whole[512];
        VerbaLinea line = {.out = whole, .capacity = EMBED_SIZEOF(whole)};
        mmgr_line_put(&line, "\\documentclass{article}\n\\usepackage{booktabs,longtable}\n\\begin{document}\nTop\n\n"
                             "\\vspace{");
        mmgr_line_put(&line, s_spaces[at]);
        mmgr_line_put(&line, "}\n\\begin{longtable}{ll}\n\\toprule\nName & Meaning \\\\\n\\midrule\n\\endhead\n"
                             "Key & Value \\\\\nLast & Value \\\\\n\\end{longtable}\n\\end{document}\n");
        TEST_ASSERT_TRUE(mmgr_line_finish(&line) != 0ULL);
        CliPreviewItems items;
        positioned(whole, &items);
        CliPreviewItem name = {0};
        CliPreviewItem key = {0};
        TEST_ASSERT_TRUE(runs_reading(&items, "Name", &name) >= 1u);
        TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "Key", &key));
        int rule = 0x7fffffff;
        for (unsigned int one = 0u; one < items.items; one += 1u)
        {
            const CliPreviewItem item = item_of(&items, one);
            rule = ((item.type == CLI_PREVIEW_ITEM_RULE) && (item.y < rule)) ? item.y : rule;
        }
        released(&items);
        TEST_ASSERT_EQUAL_INT(page_of(&key), rule / PAGE_PITCH);
        pages |= 1u << (unsigned int)page_of(&key);
    }
    // the table stands on the first page at some of the places, and on the second at others
    TEST_ASSERT_EQUAL_UINT(3u, pages);
}

void test_a_length_keeps_the_decimals_of_its_number(void)
{
    // the word starts after 0.5298 of the measure, and 0.5290 of the measure is less
    static const char *const s_shares[] = {"0.5298", "0.5290"};
    int left[2] = {0, 0};
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        char whole[256];
        VerbaLinea line = {.out = whole, .capacity = EMBED_SIZEOF(whole)};
        mmgr_line_put(&line, "\\documentclass{article}\n\\begin{document}\n\\noindent\\hspace*{");
        mmgr_line_put(&line, s_shares[at]);
        mmgr_line_put(&line, "\\linewidth}Word\n\\end{document}\n");
        TEST_ASSERT_TRUE(mmgr_line_finish(&line) != 0ULL);
        CliPreviewItems items;
        positioned(whole, &items);
        CliPreviewItem word = {0};
        TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "Word", &word));
        left[at] = word.x;
        released(&items);
    }
    TEST_ASSERT_GREATER_THAN_INT(left[1], left[0]);
}

// The count of the spaces above a long table that leave the line after the table on the table's page. The space around
// the table is `space`
static unsigned int lines_kept(const char *space)
{
    unsigned int kept = 0u;
    for (unsigned int above = 480u; above < 550u; above += 2u)
    {
        char whole[512];
        VerbaLinea line = {.out = whole, .capacity = EMBED_SIZEOF(whole)};
        mmgr_line_put(&line, "\\documentclass{article}\n\\usepackage{longtable}\n\\setlength{\\LTpre}{");
        mmgr_line_put(&line, space);
        mmgr_line_put(&line, "}\n\\setlength{\\LTpost}{");
        mmgr_line_put(&line, space);
        mmgr_line_put(&line, "}\n\\begin{document}\nTop\n\n\\vspace{");
        mmgr_line_decimal(&line, above, 1u);
        mmgr_line_put(&line,
                      "pt}\n\\begin{longtable}{ll}\nKey & Value \\\\\n\\end{longtable}\nBelow\n\\end{document}\n");
        TEST_ASSERT_TRUE(mmgr_line_finish(&line) != 0ULL);
        CliPreviewItems items;
        positioned(whole, &items);
        CliPreviewItem below = {0};
        TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "Below", &below));
        kept += (page_of(&below) == 0) ? 1u : 0u;
        released(&items);
    }
    return kept;
}

void test_the_space_around_a_long_table_shrinks_as_the_length_that_sets_it(void)
{
    // a length that takes the value of another takes its stretch and its shrink with it
    const unsigned int named = lines_kept("\\medskipamount");
    TEST_ASSERT_EQUAL_UINT(lines_kept("6pt plus 2pt minus 2pt"), named);
    TEST_ASSERT_GREATER_THAN_UINT(lines_kept("6pt"), named);
    TEST_ASSERT_LESS_THAN_UINT(35u, named);
}

// The count of the spaces above a paragraph that leave its lines on two pages. The penalty after a line that ends in a
// hyphen is `penalty`
static unsigned int paragraphs_parted(const char *penalty)
{
    unsigned int parted = 0u;
    for (unsigned int above = 480u; above < 550u; above += 2u)
    {
        char whole[1024];
        VerbaLinea line = {.out = whole, .capacity = EMBED_SIZEOF(whole)};
        mmgr_line_put(&line, "\\documentclass{article}\n\\setlength{\\textwidth}{60pt}\n\\clubpenalty=0\n"
                             "\\widowpenalty=0\n\\brokenpenalty=");
        mmgr_line_put(&line, penalty);
        mmgr_line_put(&line, "\n\\begin{document}\nTop\n\n\\vspace{");
        mmgr_line_decimal(&line, above, 1u);
        mmgr_line_put(&line, "pt}\n\\noindent Abcdefghij-klmnopqrs\n\\end{document}\n");
        TEST_ASSERT_TRUE(mmgr_line_finish(&line) != 0ULL);
        CliPreviewItems items;
        positioned(whole, &items);
        CliPreviewItem first = {0};
        CliPreviewItem second = {0};
        TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "Abcdefghij-", &first));
        TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "klmnopqrs", &second));
        parted += (page_of(&first) != page_of(&second)) ? 1u : 0u;
        released(&items);
    }
    return parted;
}

void test_a_page_ends_after_a_hyphen_where_brokenpenalty_allows_it(void)
{
    // the word is wider than the measure, and thus its line ends at its hyphen
    TEST_ASSERT_GREATER_THAN_UINT(0u, paragraphs_parted("0"));
    TEST_ASSERT_EQUAL_UINT(0u, paragraphs_parted("10000"));
}

// the places of the runs of a cell `width` points wide, whose column sets `before` first, as one sum
static long long cell_places(unsigned int width, const char *before)
{
    char whole[1024];
    VerbaLinea line = {.out = whole, .capacity = EMBED_SIZEOF(whole)};
    mmgr_line_put(&line, "\\documentclass{article}\n\\begin{document}\n\\begin{tabular}{>{");
    mmgr_line_put(&line, before);
    mmgr_line_put(&line, "}p{");
    mmgr_line_decimal(&line, width, 1u);
    mmgr_line_put(&line, "pt}}\nThe quick brown fox jumps over the lazy dog, and extraordinarily complicated "
                         "representations follow it through the neighbourhood of the river.\n\\end{tabular}\n"
                         "\\end{document}\n");
    TEST_ASSERT_TRUE(mmgr_line_finish(&line) != 0ULL);
    CliPreviewItems items;
    positioned(whole, &items);
    long long sum = 0;
    for (unsigned int at = 0u; at < items.items; at += 1u)
    {
        const CliPreviewItem item = item_of(&items, at);
        // the places of a page are far inside a long long
        sum += (item.type == CLI_PREVIEW_ITEM_TEXT) ? ((long long)item.y * 1009LL) + item.x + item.width : 0LL;
    }
    released(&items);
    return sum;
}

void test_a_cell_of_a_fixed_width_breaks_its_lines_as_sloppy_does(void)
{
    unsigned int apart = 0u;
    for (unsigned int width = 60u; width < 140u; width += 4u)
    {
        const long long set = cell_places(width, "");
        TEST_ASSERT_EQUAL_INT64(cell_places(width, "\\tolerance=9999 \\setlength{\\emergencystretch}{30pt}"), set);
        apart += (cell_places(width, "\\tolerance=200 \\setlength{\\emergencystretch}{0pt}") != set) ? 1u : 0u;
    }
    // the tolerance of the text around the table gives other lines at some of the widths
    TEST_ASSERT_GREATER_THAN_UINT(0u, apart);
}

// The places of a text with the line `package` in its preamble. `capital` takes the left end of a line that starts
// with T, and `small` that of one that starts with h. `end` takes the end of the widest line
static void line_ends(const char *package, int *capital, int *small, int *end)
{
    char whole[2048];
    VerbaLinea line = {.out = whole, .capacity = EMBED_SIZEOF(whole)};
    mmgr_line_put(&line, "\\documentclass{article}\n");
    mmgr_line_put(&line, package);
    mmgr_line_put(&line, "\n\\begin{document}\n\\noindent Tall\n\n\\noindent hall\n\n\\noindent");
    for (unsigned int word = 0u; word < 60u; word += 1u)
    {
        mmgr_line_put(&line, ((word % 3u) == 0u) ? " alpha," : (((word % 3u) == 1u) ? " beta," : " gamma,"));
    }
    mmgr_line_put(&line, "\n\\end{document}\n");
    TEST_ASSERT_TRUE(mmgr_line_finish(&line) != 0ULL);
    CliPreviewItems items;
    positioned(whole, &items);
    CliPreviewItem run = {0};
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "Tall", &run));
    *capital = run.x;
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "hall", &run));
    *small = run.x;
    *end = 0;
    for (unsigned int at = 0u; at < items.items; at += 1u)
    {
        const CliPreviewItem item = item_of(&items, at);
        const int past = item.x + item.width;
        *end = ((item.type == CLI_PREVIEW_ITEM_TEXT) && (past > *end)) ? past : *end;
    }
    released(&items);
}

void test_the_ends_of_a_line_hang_into_the_margins_under_microtype(void)
{
    if (!serif_measured())
    {
        TEST_IGNORE_MESSAGE("no Linux Libertine on this machine");
    }
    int capital = 0;
    int small = 0;
    int end = 0;
    line_ends("", &capital, &small, &end);
    TEST_ASSERT_EQUAL_INT(small, capital);
    TEST_ASSERT_INT_WITHIN(2, small + 34500, end);
    line_ends("\\usepackage[protrusion=false]{microtype}", &capital, &small, &end);
    TEST_ASSERT_EQUAL_INT(small, capital);
    TEST_ASSERT_INT_WITHIN(2, small + 34500, end);
    // a twentieth of the T of 10 points hangs to the left, and half of the comma to the right
    line_ends("\\usepackage{microtype}", &capital, &small, &end);
    TEST_ASSERT_INT_WITHIN(12, 32, small - capital);
    TEST_ASSERT_INT_WITHIN(45, 115, end - (small + 34500));
    // a text can give a character its own part
    line_ends("\\usepackage{microtype}\n\\SetProtrusion{encoding = *}{T = {500,}, {,} = {,0}}", &capital, &small, &end);
    TEST_ASSERT_INT_WITHIN(120, 320, small - capital);
    TEST_ASSERT_INT_WITHIN(2, small + 34500, end);
}

void test_a_long_line_of_verbatim_breaks_as_fvextra_breaks_it(void)
{
    CliPreviewItems items;
    positioned("\\documentclass{article}\n\\usepackage{fvextra}\n\\fvset{breaklines=true,fontsize=\\small}\n"
               "\\begin{document}\n\\begin{Verbatim}\nshort\n"
               "aaaaaaaaaaaaaaaaaaa bbbbbbbbbbbbbbbbbbb ccccccccccccccccccc ddddddddddddddddddd eeeeeeeeeeeeeeeeeee\n"
               "\\end{Verbatim}\n\\begin{Verbatim}[breaklines=false,fontsize=\\tiny]\nwhole\n\\end{Verbatim}\n"
               "\\begin{verbatim}\nplain\n\\end{verbatim}\n\\end{document}\n",
               &items);
    CliPreviewItem first = {0};
    CliPreviewItem last = {0};
    CliPreviewItem whole = {0};
    CliPreviewItem plain = {0};
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "short", &first));
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "ddddddddddddddddddd", &last));
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "whole", &whole));
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "plain", &plain));
    // the type is the 9 points of \small, and the fourth word goes on four cells past the start of the text
    const int cell = first.width / 5;
    TEST_ASSERT_INT_WITHIN(5, (plain.width * 9) / 10, first.width);
    TEST_ASSERT_INT_WITHIN(5, plain.width / 2, whole.width);
    TEST_ASSERT_INT_WITHIN(8, first.x + (4 * cell), last.x);
    TEST_ASSERT_TRUE(baseline_of(&last) >= (baseline_of(&first) + 2100));
    // the mark ends two cells before that word, on its line
    unsigned int marks = 0u;
    for (unsigned int at = 0u; at < items.items; at += 1u)
    {
        const CliPreviewItem item = item_of(&items, at);
        const int apart = baseline_of(&item) - baseline_of(&last);
        const int before = (item.x + item.width) < last.x;
        if ((item.type == CLI_PREVIEW_ITEM_TEXT) && before && (apart > -100) && (apart < 100))
        {
            TEST_ASSERT_INT_WITHIN(8, last.x - (2 * cell), item.x + item.width);
            marks += 1u;
        }
    }
    TEST_ASSERT_EQUAL_UINT(1u, marks);
    released(&items);
}

void test_a_line_end_under_centering_ends_its_paragraph(void)
{
    CliPreviewItems items;
    positioned("\\documentclass{article}\n\\begin{document}\n{\\centering\nAlpha\n\nAlpha beta\n\n"
               "{\\footnotesize Upper \\\\\nMiddle \\\\\nLower}\n\n}\n\\noindent Left\n\\end{document}\n",
               &items);
    CliPreviewItem upper = {0};
    CliPreviewItem middle = {0};
    CliPreviewItem lower = {0};
    CliPreviewItem left = {0};
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "Upper", &upper));
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "Middle", &middle));
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "Lower", &lower));
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "Left", &left));
    // the middle line ends in the small type, with its 9.5 points, and the last after it, with the 12 of the text
    TEST_ASSERT_INT_WITHIN(2, 950, baseline_of(&middle) - baseline_of(&upper));
    TEST_ASSERT_INT_WITHIN(2, 1200, baseline_of(&lower) - baseline_of(&middle));
    // each line is in the middle of the 345 points of the text, with no indent
    TEST_ASSERT_INT_WITHIN(3, left.x + 17250, upper.x + (upper.width / 2));
    TEST_ASSERT_INT_WITHIN(3, left.x + 17250, lower.x + (lower.width / 2));
    released(&items);
}

// the first picture that `options` sets the file `name` of `folder` with, copied into `picture`, and the count of the
// pictures
static unsigned int pictures_of(const char *folder, const char *name, const char *options, CliPreviewItem *picture)
{
    char whole[512];
    VerbaLinea line = {.out = whole, .capacity = EMBED_SIZEOF(whole)};
    mmgr_line_put(&line, "\\documentclass{article}\n\\usepackage{graphicx}\n\\begin{document}\n\\includegraphics");
    mmgr_line_put(&line, options);
    mmgr_line_put(&line, "{");
    mmgr_line_put(&line, name);
    mmgr_line_put(&line, "}\n\\end{document}\n");
    const unsigned long long length = mmgr_line_finish(&line);
    TEST_ASSERT_TRUE(length != 0ULL);
    CliPreviewItems items = {0};
    TEST_ASSERT_EQUAL_INT(1, EMBED_CALL(cli_preview_latex.layout, CliPreviewLatexCfg, .text = whole, .length = length,
                                        .folder = folder, .plugin = "tex", .items = &items));
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < items.items; at += 1u)
    {
        const CliPreviewItem item = item_of(&items, at);
        if (item.type == CLI_PREVIEW_ITEM_PICTURE)
        {
            *picture = (count == 0u) ? item : *picture;
            count += 1u;
        }
    }
    released(&items);
    return count;
}

// the same for the test's PNG. The suite runs in build/cli_unit, two folders under the tree's top
static unsigned int pictures_set(const char *options, CliPreviewItem *picture)
{
    return pictures_of("../../theory/theory/cryptography/twiddle_constants", "twiddle_group_in_field", options,
                       picture);
}

void test_a_graphic_goes_into_its_line_as_one_box(void)
{
    static const char s_text[] = "\\documentclass{article}\n\\usepackage{graphicx}\n\\begin{document}\n"
                                 "\\noindent Before \\includegraphics[width=60pt,height=40pt]{twiddle_group_in_field}"
                                 "\\hfill\\includegraphics[width=50pt,height=30pt]{twiddle_group_in_field}\n\n"
                                 "\\includegraphics[width=50pt,height=30pt]{twiddle_group_in_field}\n\n"
                                 "\\includegraphics[width=80pt,height=30pt]{absent}\n\\end{document}\n";
    CliPreviewItems items = {0};
    TEST_ASSERT_EQUAL_INT(1, EMBED_CALL(cli_preview_latex.layout, CliPreviewLatexCfg, .text = s_text,
                                        .length = EMBED_SIZEOF(s_text) - 1u,
                                        .folder = "../../theory/theory/cryptography/twiddle_constants", .plugin = "tex",
                                        .items = &items));
    CliPreviewItem picture[3] = {0};
    CliPreviewItem box = {0};
    unsigned int pictures = 0u;
    for (unsigned int at = 0u; at < items.items; at += 1u)
    {
        const CliPreviewItem item = item_of(&items, at);
        if ((item.type == CLI_PREVIEW_ITEM_PICTURE) && (pictures < 3u))
        {
            picture[pictures] = item;
            pictures += 1u;
        }
        box = (item.type == CLI_PREVIEW_ITEM_BOX) ? item : box;
    }
    CliPreviewItem before = {0};
    TEST_ASSERT_EQUAL_UINT(3u, pictures);
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "Before", &before));
    // the two graphics and the word before them have one baseline, and the second graphic ends the line
    TEST_ASSERT_TRUE(picture[0].x > (before.x + before.width));
    TEST_ASSERT_INT_WITHIN(1, before.y + before.height, picture[0].y + picture[0].height);
    TEST_ASSERT_INT_WITHIN(1, picture[0].y + picture[0].height, picture[1].y + picture[1].height);
    // the measure of the class is 345 points
    TEST_ASSERT_INT_WITHIN(2, before.x + 34500, picture[1].x + picture[1].width);
    // a paragraph that starts with a graphic has its indent of 15 points
    TEST_ASSERT_INT_WITHIN(2, before.x + 1500, picture[2].x);
    TEST_ASSERT_TRUE(picture[2].y >= (picture[0].y + picture[0].height));
    // a file that is not there shows as a box of the size that the text gives, with the name in it
    TEST_ASSERT_EQUAL_INT(8000, box.width);
    TEST_ASSERT_EQUAL_INT(3000, box.height);
    CliPreviewItem name = {0};
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "absent", &name));
    TEST_ASSERT_TRUE((name.x > box.x) && ((name.x + name.width) < (box.x + box.width)));
    TEST_ASSERT_TRUE((name.y > box.y) && ((name.y + name.height) < (box.y + box.height)));
    released(&items);
}

void test_a_page_of_a_pdf_sets_as_a_picture_of_its_box(void)
{
    CliPreviewItem natural = {0};
    CliPreviewItem paged = {0};
    TEST_ASSERT_EQUAL_UINT(
        1u, pictures_of("../../theory/theory/Salishan/chapters", "corpus-derivation", "[width=300pt]", &natural));
    TEST_ASSERT_EQUAL_INT(30000, natural.width);
    // the page is 972 by 403.2 big points
    TEST_ASSERT_INT_WITHIN(1, 12444, natural.height);
    TEST_ASSERT_EQUAL_UINT(0u, natural.page);
    // a file with its objects in packed streams gives the box of its page too, and the option counts from 1
    TEST_ASSERT_EQUAL_UINT(1u, pictures_of("../../theory/theory/quantum", "quantum", "[page=3,scale=0.5]", &paged));
    TEST_ASSERT_EQUAL_UINT(2u, paged.page);
    TEST_ASSERT_INT_WITHIN(2, 29875, paged.width);
    TEST_ASSERT_INT_WITHIN(2, 42253, paged.height);
}

void test_a_png_sets_as_a_picture_of_its_size_and_its_scale(void)
{
    CliPreviewItem natural = {0};
    CliPreviewItem half = {0};
    CliPreviewItem wide = {0};
    TEST_ASSERT_EQUAL_UINT(1u, pictures_set("", &natural));
    TEST_ASSERT_TRUE(natural.length > 0u);
    TEST_ASSERT_EQUAL_UINT(1u, pictures_set("[scale=0.5]", &half));
    TEST_ASSERT_INT_WITHIN(1, natural.width / 2, half.width);
    TEST_ASSERT_INT_WITHIN(1, natural.height / 2, half.height);
    // a width in points is in the items' hundredths, and the height keeps the file's proportions
    TEST_ASSERT_EQUAL_UINT(1u, pictures_set("[width=100pt]", &wide));
    TEST_ASSERT_EQUAL_INT(10000, wide.width);
    TEST_ASSERT_INT_WITHIN(1, (int)((10000LL * natural.height) / natural.width), wide.height);
}

// the item number `which` of the type `type` among `items`, an empty one where there are fewer
static CliPreviewItem item_typed(const CliPreviewItems *items, unsigned int type, unsigned int which)
{
    unsigned int seen = 0u;
    for (unsigned int at = 0u; at < items->items; at += 1u)
    {
        const CliPreviewItem item = item_of(items, at);
        if (item.type != type)
        {
            continue;
        }
        if (seen == which)
        {
            return item;
        }
        seen += 1u;
    }
    return (CliPreviewItem){0};
}

void test_an_fbox_draws_its_frame_around_its_text(void)
{
    CliPreviewItems items;
    positioned("\\documentclass{article}\n\\begin{document}\nBefore \\fbox{frame} after.\n\\end{document}\n", &items);
    CliPreviewItem run = {0};
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "frame", &run));
    TEST_ASSERT_EQUAL_UINT(4u, items_of(&items, CLI_PREVIEW_ITEM_RULE));
    const CliPreviewItem side = item_typed(&items, CLI_PREVIEW_ITEM_RULE, 0u);
    // \fboxsep is 3 points and \fboxrule 0.4 of a point, on each side of the text
    TEST_ASSERT_INT_WITHIN(3, run.width + 680, side.width);
    TEST_ASSERT_INT_WITHIN(1, 40, side.height);
    TEST_ASSERT_INT_WITHIN(2, run.x - 340, side.x);
    CliPreviewItem after = {0};
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "after.", &after));
    TEST_ASSERT_TRUE(after.x > side.x + side.width);
    released(&items);
}

void test_a_colorbox_draws_its_ground_under_its_text(void)
{
    CliPreviewItems items;
    positioned("\\documentclass{article}\n\\usepackage{xcolor}\n\\begin{document}\n"
               "Before \\colorbox{yellow}{two words} and \\fcolorbox{red}{lime}{both}.\n\\end{document}\n",
               &items);
    CliPreviewItem run = {0};
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "both", &run));
    // the first box is a ground alone, and the second a ground and the four sides of its frame
    TEST_ASSERT_EQUAL_UINT(6u, items_of(&items, CLI_PREVIEW_ITEM_RULE));
    const CliPreviewItem ground = item_typed(&items, CLI_PREVIEW_ITEM_RULE, 0u);
    TEST_ASSERT_EQUAL_HEX32(CLI_PREVIEW_ROLE_INK | 0xffff00u, ground.role);
    const CliPreviewItem other = item_typed(&items, CLI_PREVIEW_ITEM_RULE, 1u);
    TEST_ASSERT_EQUAL_HEX32(CLI_PREVIEW_ROLE_INK | 0xbfff00u, other.role);
    TEST_ASSERT_INT_WITHIN(3, run.width + 680, other.width);
    TEST_ASSERT_EQUAL_HEX32(CLI_PREVIEW_ROLE_INK | 0xff0000u, item_typed(&items, CLI_PREVIEW_ITEM_RULE, 2u).role);
    // the text comes after its ground, thus it draws over it
    unsigned int ground_at = items.items;
    unsigned int run_at = 0u;
    for (unsigned int at = 0u; at < items.items; at += 1u)
    {
        const CliPreviewItem item = item_of(&items, at);
        ground_at = ((item.type == CLI_PREVIEW_ITEM_RULE) && (item.role == other.role)) ? at : ground_at;
        run_at = ((item.type == CLI_PREVIEW_ITEM_TEXT) && (item.x == run.x) && (item.y == run.y)) ? at : run_at;
    }
    TEST_ASSERT_TRUE(ground_at < run_at);
    TEST_ASSERT_EQUAL_UINT(0u, runs_reading(&items, "yellow", EMBED_NULL));
    released(&items);
}

void test_a_tikz_path_runs_between_its_coordinates(void)
{
    CliPreviewItems items;
    positioned("\\documentclass{article}\n\\usepackage{tikz}\n\\begin{document}\n\\begin{tikzpicture}\n"
               "\\draw (1,1) -- (3,2);\n\\draw[red] (1,1) rectangle (3,2);\n\\node at (2,1.5) {box};\n"
               "\\end{tikzpicture}\n\\end{document}\n",
               &items);
    TEST_ASSERT_EQUAL_UINT(1u, items_of(&items, CLI_PREVIEW_ITEM_SEGMENT));
    TEST_ASSERT_EQUAL_UINT(1u, items_of(&items, CLI_PREVIEW_ITEM_BOX));
    const CliPreviewItem line = item_typed(&items, CLI_PREVIEW_ITEM_SEGMENT, 0u);
    const CliPreviewItem box = item_typed(&items, CLI_PREVIEW_ITEM_BOX, 0u);
    // two centimeters are 56.91 points, and a line up has its height below zero
    TEST_ASSERT_INT_WITHIN(1, 5691, line.width);
    TEST_ASSERT_INT_WITHIN(1, -2845, line.height);
    TEST_ASSERT_INT_WITHIN(1, 5691, box.width);
    TEST_ASSERT_INT_WITHIN(1, 2845, box.height);
    TEST_ASSERT_INT_WITHIN(1, line.x, box.x);
    TEST_ASSERT_INT_WITHIN(1, line.y, box.y + box.height);
    TEST_ASSERT_EQUAL_HEX32(CLI_PREVIEW_ROLE_INK | 0xff0000u, box.stroke);
    CliPreviewItem run = {0};
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "box", &run));
    TEST_ASSERT_INT_WITHIN(3, box.x + (box.width / 2), run.x + (run.width / 2));
    released(&items);
}

void test_a_tikz_arrow_has_one_tip_at_the_end_of_its_path(void)
{
    CliPreviewItems items;
    positioned("\\documentclass{article}\n\\usepackage{tikz}\n\\begin{document}\n\\begin{tikzpicture}[scale=2]\n"
               "\\coordinate (a) at (0,0);\n\\draw[->] (a) -- (1,0) node[right] {east} |- ++(-1,1) -- cycle;\n"
               "\\end{tikzpicture}\n\\end{document}\n",
               &items);
    // one line, a line in two parts and the line back, then the three sides of the tip
    TEST_ASSERT_EQUAL_UINT(7u, items_of(&items, CLI_PREVIEW_ITEM_SEGMENT));
    TEST_ASSERT_INT_WITHIN(1, 5691, item_typed(&items, CLI_PREVIEW_ITEM_SEGMENT, 0u).width);
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "east", EMBED_NULL));
    released(&items);
}
