// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_preview_latex.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/preview/preview_latex.c
//
// A LaTeX text sets out as items sorted by their blocks' tops: a heading with its number, a paragraph whose lines but
// the last are justified, a display with its number that a reference reads, a fraction's rule, a list's labels, a
// table's rules, a macro of the text expanded, and a command that the layout does not know shown in the signal
#include "ui/cli/src/preview/preview.h"
#include "ui/cli/src/preview/preview_latex.h"
#include "ui/cli/src/preview/preview_markdown.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"
#include "verba_scribo/verba_linea.h"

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
        .cell = items->cell, .offset = CLI_PREVIEW_ITEM_AT(at), .dst = &item, .bytes = sizeof(item)});
    return item;
}

// the block `at` of `items`, read out of its cell
static CliPreviewBlock block_of(const CliPreviewItems *items, unsigned int at)
{
    CliPreviewBlock block = {0};
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = items->cell, .offset = CLI_PREVIEW_BLOCK_AT(items, at), .dst = &block, .bytes = sizeof(block)});
    return block;
}

// whether the `length` bytes at `at` of the text of `items` read `text`
static int text_reads(const CliPreviewItems *items, unsigned int at, unsigned int length, const char *text)
{
    return g_platform_guard->movable_buf_compare(
               &(CarcerMovableCfg){.cell = items->text_cell, .offset = at, .src = text, .bytes = length}) == 0;
}

// how many runs of `items` read `text` whole, and the last of them into `run_out` where that is not NULL
static unsigned int runs_reading(const CliPreviewItems *items, const char *text, CliPreviewItem *run_out)
{
    const unsigned long long length = CLI_UNITY_LENGTH(text);
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < items->items; at += 1u)
    {
        const CliPreviewItem run = item_of(items, at);
        if ((run.type == CLI_PREVIEW_ITEM_TEXT) && (run.length == length) &&
            text_reads(items, run.text, run.length, text))
        {
            count += 1u;
            if (run_out != NULL)
            {
                *run_out = run;
            }
        }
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
                                        .length = CLI_UNITY_LENGTH(text), .items = items));
}

// the cells of `items` released
static void released(CliPreviewItems *items)
{
    if (items->cell != NULL)
    {
        (void)g_platform_guard->movable_buf_release(items->cell, g_cli_preview_owner);
    }
    if (items->text_cell != NULL)
    {
        (void)g_platform_guard->movable_buf_release(items->text_cell, g_cli_preview_owner);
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
    TEST_ASSERT_EQUAL_UINT(2u, runs_reading(&items, "(1)", NULL));
    TEST_ASSERT_TRUE(runs_reading(&items, "1.", NULL) >= 1u);
    TEST_ASSERT_TRUE(runs_reading(&items, "text", NULL) == 1u);
    // the preamble sets nothing
    TEST_ASSERT_EQUAL_UINT(0u, runs_reading(&items, "article", NULL));
    // the fraction draws its bar
    TEST_ASSERT_TRUE(items_of(&items, CLI_PREVIEW_ITEM_RULE) >= 1u);
    int top = -1;
    for (unsigned int at = 0u; at < items.blocks; at += 1u)
    {
        const CliPreviewBlock block = block_of(&items, at);
        TEST_ASSERT_TRUE(block.top >= top);
        top = block.top;
    }
    // The text sets in the window's text face and the math in the math face. Each run has its baseline at its foot,
    // and the two share the line's baseline
    CliPreviewItem run = {0};
    CliPreviewItem letter = {0};
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "Some", &run));
    TEST_ASSERT_EQUAL_UINT(CLI_PREVIEW_FACE_SANS, run.face);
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
        TEST_ASSERT_INT_WITHIN(2, rights[0], rights[line]);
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
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "\xe2\x84\x9d", NULL));
    // the definitions themselves set nothing
    TEST_ASSERT_EQUAL_UINT(0u, runs_reading(&items, "newcommand", NULL));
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
    TEST_ASSERT_EQUAL_UINT(2u, runs_reading(&items, "\xe2\x80\xa2", NULL));
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "1.", NULL));
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "2.", NULL));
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
    // a thick space parts each relation from the cells on both sides, so no run joins them
    TEST_ASSERT_EQUAL_UINT(0u, runs_reading(&items, "a=", NULL));
    TEST_ASSERT_EQUAL_UINT(0u, runs_reading(&items, "=b", NULL));
    CliPreviewItem equals = {0};
    CliPreviewItem less = {0};
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "=", &equals));
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "\xe2\x89\xa4", &less));
    // the relations of the two rows start at one column
    TEST_ASSERT_INT_WITHIN(1, equals.x, less.x);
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
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "\xe2\x9f\xb8", NULL));
    // amsmath sets \implies as \;\Longrightarrow\;, a thick space and the relation's own thick space on each side
    TEST_ASSERT_TRUE(arrow.x - (before.x + before.width) >= 8);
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
    // centers the measure on the page, so its right end is as far from the page's right as its left is from the left
    CliPreviewItem words = {0};
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "Words", &words));
    const int right = items.page_width - words.x;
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
        TEST_ASSERT_TRUE(item.x + item.width <= right + 1);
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
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "A", NULL));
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
    TEST_ASSERT_EQUAL_INT(6143, items.page_width);
    TEST_ASSERT_EQUAL_INT(7950, items.page_height);
    TEST_ASSERT_EQUAL_INT(120, items.page_gap);
    // The measure starts 1in and \oddsidemargin of 62pt in, and the text block 1in, \topmargin of 16pt, \headheight
    // and \headsep down. The first baseline is \topskip below its top
    CliPreviewItem hello = {0};
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "Hello", &hello));
    TEST_ASSERT_INT_WITHIN(1, 1343, hello.x);
    TEST_ASSERT_INT_WITHIN(1, 120 + 1253 + 100, baseline_of(&hello));
    TEST_ASSERT_EQUAL_UINT(100u, hello.size);
    // the page's number is \footskip under the 550pt text block, centered on the measure
    CliPreviewItem number = {0};
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "1", &number));
    TEST_ASSERT_INT_WITHIN(1, 120 + 1253 + 5500 + 300, baseline_of(&number));
    TEST_ASSERT_INT_WITHIN(1, 1343 + 1725, number.x + (number.width / 2));
    released(&items);
}

void test_the_words_of_a_last_line_stand_a_space_of_the_face_apart(void)
{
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
        VerbaLinea line = {.out = shown, .capacity = sizeof(shown)};
        mmgr_line_put(&line, "the word ");
        mmgr_line_put(&line, s_words[at]);
        (void)mmgr_line_finish(&line);
        TEST_ASSERT_EQUAL_UINT_MESSAGE(1u, runs_reading(&items, s_words[at], &word), shown);
        if (at > 0u)
        {
            TEST_ASSERT_INT_WITHIN_MESSAGE(4, 27, word.x - (last.x + last.width), shown);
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
    TEST_ASSERT_EQUAL_INT(5975, items.page_width);
    CliPreviewItem first = {0};
    CliPreviewItem second = {0};
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "First", &first));
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "Second", &second));
    TEST_ASSERT_INT_WITHIN(1, 1033, first.x);
    TEST_ASSERT_EQUAL_UINT(120u, second.size);
    // the paragraph's indent is the 0pt that the text set, and the baselines are the 12pt class's 14.5pt apart
    TEST_ASSERT_EQUAL_INT(first.x, second.x);
    TEST_ASSERT_INT_WITHIN(1, 145, baseline_of(&second) - baseline_of(&first));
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
    // the text block starts one inch in and one inch down
    TEST_ASSERT_INT_WITHIN(1, 723, one.x);
    TEST_ASSERT_INT_WITHIN(1, 120 + 723 + 100, baseline_of(&one));
    // the baselines are twice the 12pt baselineskip apart
    TEST_ASSERT_INT_WITHIN(1, 240, baseline_of(&two) - baseline_of(&one));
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
    TEST_ASSERT_INT_WITHIN(1, 723, one.x);
    TEST_ASSERT_INT_WITHIN(1, 1445, two.x);
    TEST_ASSERT_INT_WITHIN(1, 723, three.x);
    TEST_ASSERT_TRUE(two.y > one.y + 7000);
    TEST_ASSERT_TRUE(three.y > two.y + 7000);
    // the new block starts one inch down on its page, as the first did, to the pixel that a page top rounds to
    TEST_ASSERT_INT_WITHIN(1, baseline_of(&two) - baseline_of(&one), baseline_of(&three) - baseline_of(&two));
    released(&items);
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
    TEST_ASSERT_INT_WITHIN(1, 120, plain);
    TEST_ASSERT_INT_WITHIN(1, 2 * plain, rows_apart(&items, "e", "g"));
    TEST_ASSERT_INT_WITHIN(1, (3 * plain) / 2, rows_apart(&items, "i", "k"));
    TEST_ASSERT_INT_WITHIN(1, plain, rows_apart(&items, "m", "o"));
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
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "2", NULL));
    // The footnote ends at the foot of the first page's text block, under every line of the text on that page. The
    // lines that the page cannot hold go to the second page, whose text block starts a page and a gap down
    const int foot = 120 + 1253 + 5500;
    const int second_top = 120 + 7950 + 120 + 1253;
    CliPreviewItem note = {0};
    TEST_ASSERT_EQUAL_UINT(1u, runs_reading(&items, "Footnoted", &note));
    TEST_ASSERT_TRUE(baseline_of(&note) <= foot);
    TEST_ASSERT_TRUE(baseline_of(&note) > foot - 120);
    unsigned int first_page = 0u;
    unsigned int second_page = 0u;
    for (unsigned int at = 0u; at < items.items; at += 1u)
    {
        const CliPreviewItem item = item_of(&items, at);
        if ((item.type != CLI_PREVIEW_ITEM_TEXT) || !text_reads(&items, item.text, 7u, "Another"))
        {
            continue;
        }
        TEST_ASSERT_TRUE((baseline_of(&item) < baseline_of(&note) - 70) || (baseline_of(&item) > second_top));
        first_page += (baseline_of(&item) < second_top) ? 1u : 0u;
        second_page += (baseline_of(&item) > second_top) ? 1u : 0u;
    }
    TEST_ASSERT_EQUAL_UINT(60u, first_page + second_page);
    TEST_ASSERT_TRUE(first_page > 30u);
    TEST_ASSERT_TRUE(second_page > 0u);
    released(&items);
}
