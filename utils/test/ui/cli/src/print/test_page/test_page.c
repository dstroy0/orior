// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_page.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/print/page.c
//
// Its cases come from the first suite test_page.
//
// test_page.c: print layout: a long line wraps under itself, pages break by rows, and page ranges and gray read as
// written
#include "ui/cli/src/command_line/callback_cfg.h"
#include "ui/cli/src/print/print.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// the listing of `count` lines, line `at` the text `lines(at)`
static const CliPrintListing *listing_of(unsigned int count, const char *(*lines)(const CliAtCfg *args))
{
    static char s_text[1u << 16u];
    VerbaLinea text = {s_text, sizeof(s_text), 0ULL};
    mmgr_line_put(&text, "{\"title\":\"t\",\"lines\":[");
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        mmgr_line_put(&text, (at > 0u) ? ",{\"number\":" : "{\"number\":");
        mmgr_line_decimal(&text, at + 1u, 1u);
        mmgr_line_put(&text, ",\"runs\":[{\"text\":");
        EMBED_CALL(cli_json_tree_text_length.json_quote, CliJsonTreeTextLengthCfg, .out = &text,
                   .text = EMBED_CALL(lines, CliAtCfg, .at = at),
                   .length = CLI_UNITY_LENGTH(EMBED_CALL(lines, CliAtCfg, .at = at)));
        mmgr_line_put(&text, ",\"color\":\"#112233\"}]}");
    }
    mmgr_line_put(&text, "],\"tab\":4}");
    unsigned int read = CLI_JSON_NONE;
    const CliJson *const json = cli_unity_parsed(s_text, text.at, &read);
    char why[256];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    CliPrintListing *listing = NULL;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_print_json.listing_read, CliPrintJsonCfg, .json = json, .node = read,
                                .listing_pointer = &listing, .err_msg = &err_msg));
    return listing;
}

// a short line, a line of two hundred bytes, and a line starting with a tab
static const char *three_lines(const CliAtCfg *args)
{
    static char s_long[201];
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'x', .bytes = 200u});
    s_long[200] = '\0';
    return (args->at == 0u) ? "short" : ((args->at == 1u) ? s_long : "\tafter");
}

// each line's text is its index
static const char *numbered_lines(const CliAtCfg *args)
{
    static char s_number[16];
    VerbaLinea line = {s_number, sizeof(s_number), 0ULL};
    mmgr_line_decimal(&line, args->at, 1u);
    (void)mmgr_line_finish(&line);
    return s_number;
}

// a layout on A4, portrait or landscape, in color, every page
static CliPrintLayout a4_layout(int landscape)
{
    CliPrintLayout layout;
    memor.set(&(MemoriaCfg){.dst = &layout, .val = 0, .bytes = sizeof(layout)});
    memor.cpy(&(MemoriaCfg){.dst = layout.paper, .src = "a4", .bytes = 3u});
    layout.landscape = landscape;
    layout.copies = 1u;
    return layout;
}

// a portrait layout printing pages 1 to 3 and 5
static CliPrintLayout ranged_layout(void)
{
    CliPrintLayout layout = a4_layout(0);
    memor.cpy(&(MemoriaCfg){.dst = layout.pages, .src = "1-3, 5", .bytes = 7u});
    layout.has_pages = 1;
    return layout;
}

void setUp(void)
{
    cli_unity_begun();
    cli_print_alloc();
}

void tearDown(void)
{
    cli_print_release();
}

void test_a_long_lines_second_row_has_no_number(void)
{
    const CliPrintLayout layout = a4_layout(0);
    const CliPrintLaid *const positioned =
        EMBED_CALL(cli_print_layout_listing_out.position_out, CliPrintLayoutListingOutCfg,
                   .listing = listing_of(3u, three_lines), .layout = &layout);
    TEST_ASSERT_GREATER_OR_EQUAL_UINT(4u, positioned->rows);
    TEST_ASSERT_TRUE(positioned->row[0].numbered);
    TEST_ASSERT_EQUAL_UINT64(1ULL, positioned->row[0].number);
    TEST_ASSERT_TRUE(positioned->row[1].numbered);
    TEST_ASSERT_EQUAL_UINT64(2ULL, positioned->row[1].number);
    TEST_ASSERT_FALSE(positioned->row[2].numbered);
}

void test_a_long_lines_first_row_is_cut_to_the_page(void)
{
    const CliPrintLayout layout = a4_layout(0);
    const CliPrintLaid *const positioned =
        EMBED_CALL(cli_print_layout_listing_out.position_out, CliPrintLayoutListingOutCfg,
                   .listing = listing_of(3u, three_lines), .layout = &layout);
    unsigned long long width = 0ULL;
    for (unsigned int piece = 0u; piece < positioned->row[1].pieces; piece += 1u)
    {
        width += positioned->piece[positioned->row[1].first + piece].length;
    }
    TEST_ASSERT_LESS_THAN_UINT64(200ULL, width);
    TEST_ASSERT_GREATER_THAN_UINT64(60ULL, width);
}

void test_a_tab_is_four_spaces_wide(void)
{
    const CliPrintLayout layout = a4_layout(0);
    const CliPrintLaid *const positioned =
        EMBED_CALL(cli_print_layout_listing_out.position_out, CliPrintLayoutListingOutCfg,
                   .listing = listing_of(3u, three_lines), .layout = &layout);
    const CliPrintPiece *const after = &positioned->piece[positioned->row[positioned->rows - 1u].first];
    CLI_TEST_ASSERT_TEXT("    after", positioned->text + after->text, after->length);
}

void test_two_hundred_lines_alloc_at_min_three_pages(void)
{
    const CliPrintLayout layout = a4_layout(0);
    TEST_ASSERT_GREATER_OR_EQUAL_UINT(3u,
                                      EMBED_CALL(cli_print_layout_listing_out.position_out, CliPrintLayoutListingOutCfg,
                                                 .listing = listing_of(200u, numbered_lines), .layout = &layout)
                                          ->pages);
}

void test_a_landscape_page_fits_fewer_rows(void)
{
    const CliPrintLayout portrait = a4_layout(0);
    const CliPrintLayout landscape = a4_layout(1);
    const unsigned int portrait_pages =
        EMBED_CALL(cli_print_layout_listing_out.position_out, CliPrintLayoutListingOutCfg,
                   .listing = listing_of(200u, numbered_lines), .layout = &portrait)
            ->pages;
    TEST_ASSERT_GREATER_THAN_UINT(portrait_pages,
                                  EMBED_CALL(cli_print_layout_listing_out.position_out, CliPrintLayoutListingOutCfg,
                                             .listing = listing_of(200u, numbered_lines), .layout = &landscape)
                                      ->pages);
}

void test_the_named_pages_print(void)
{
    const CliPrintLayout layout = ranged_layout();
    TEST_ASSERT_TRUE(EMBED_CALL(cli_print_table.prints, CliPrintCfg, .layout = &layout, .page_u64 = 2ULL));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_print_table.prints, CliPrintCfg, .layout = &layout, .page_u64 = 5ULL));
}

void test_a_page_not_named_does_not_print(void)
{
    const CliPrintLayout layout = ranged_layout();
    TEST_ASSERT_FALSE(EMBED_CALL(cli_print_table.prints, CliPrintCfg, .layout = &layout, .page_u64 = 4ULL));
}

void test_the_page_ranges_read_as_written(void)
{
    const CliPrintLayout layout = ranged_layout();
    int low[4];
    int high[4];
    TEST_ASSERT_EQUAL_UINT(2u, EMBED_CALL(cli_print_layout_low.ranges, CliPrintLayoutLowCfg, .layout = &layout,
                                          .low = low, .high = high, .capacity = 4u));
    TEST_ASSERT_EQUAL_INT(1, low[0]);
    TEST_ASSERT_EQUAL_INT(3, high[0]);
    TEST_ASSERT_EQUAL_INT(5, low[1]);
    TEST_ASSERT_EQUAL_INT(5, high[1]);
}

void test_a_color_turns_gray_by_its_lightness(void)
{
    unsigned char rgb[3];
    EMBED_CALL(cli_print_text.color, CliPrintTextCfg, .text = "#ff0000", .length = 7ULL, .gray = 1, .rgb = rgb);
    TEST_ASSERT_EQUAL_UINT8(54u, rgb[0]);
    TEST_ASSERT_EQUAL_UINT8(54u, rgb[1]);
    TEST_ASSERT_EQUAL_UINT8(54u, rgb[2]);
}

void test_a_color_reads_as_written(void)
{
    unsigned char rgb[3];
    EMBED_CALL(cli_print_text.color, CliPrintTextCfg, .text = "#0a0b0c", .length = 7ULL, .gray = 0, .rgb = rgb);
    TEST_ASSERT_EQUAL_UINT8(10u, rgb[0]);
    TEST_ASSERT_EQUAL_UINT8(11u, rgb[1]);
    TEST_ASSERT_EQUAL_UINT8(12u, rgb[2]);
}

void test_the_papers_name_is_written_as_ipp_and_pwg_write_it(void)
{
    CliPrintLayout layout = {.paper = "character", .landscape = 0, .gray = 0, .has_pages = 0, .copies = 1u};
    TEST_ASSERT_EQUAL_STRING("na_character_8.5x11in",
                             EMBED_CALL(cli_print_layout.media, CliPrintLayoutCfg, .layout = &layout));
    CliPrintLayout a4 = {.paper = "a4", .landscape = 0, .gray = 0, .has_pages = 0, .copies = 1u};
    TEST_ASSERT_EQUAL_STRING("iso_a4_210x297mm", EMBED_CALL(cli_print_layout.media, CliPrintLayoutCfg, .layout = &a4));
}

// the layout that the JSON `text` writes read into `layout`: what the read returns, why into `why`
static int layout_read(const char *text, CliPrintLayout *layout, char *why, unsigned long long capacity)
{
    VerbaLinea err_msg = {why, capacity, 0ULL};
    unsigned int read = CLI_JSON_NONE;
    const CliJson *const json = cli_unity_parsed(text, CLI_UNITY_LENGTH(text), &read);
    const int done = EMBED_CALL(cli_print_json_node.layout_read, CliPrintJsonNodeCfg, .json = json, .node = read,
                                .layout_out = layout, .err_msg = &err_msg);
    (void)mmgr_line_finish(&err_msg);
    return done;
}

void test_a_list_of_pages_past_its_room_prints_nothing_and_one_that_fits_reads(void)
{
    static CliPrintLayout s_layout;
    static char s_text[CLI_NAME_MAX_LEN * 2u];
    char why[256];
    for (unsigned int extra = 0u; extra < 2u; extra += 1u)
    {
        // a list of CLI_NAME_MAX_LEN bytes, then one byte shorter: "1," again and again, then 9s to fill it
        VerbaLinea text = {s_text, sizeof(s_text), 0ULL};
        mmgr_line_put(&text, "{\"pages\":\"");
        for (unsigned int at = extra + 1u; at < CLI_NAME_MAX_LEN; at += 1u)
        {
            mmgr_line_ch(&text, ((at % 2u) == 0u) ? '9' : ',');
        }
        mmgr_line_put(&text, "9\"}");
        (void)mmgr_line_finish(&text);
        why[0] = '\0';
        TEST_ASSERT_EQUAL_INT(extra, layout_read(s_text, &s_layout, why, sizeof(why)));
        TEST_ASSERT_EQUAL_STRING((extra == 0u) ? "the list of pages is longer than impero reads" : "", why);
    }
    TEST_ASSERT_TRUE(s_layout.has_pages);
    TEST_ASSERT_EQUAL_UINT64(CLI_NAME_MAX_LEN - 1u,
                             cellul.len(&(CatenaFinitaCfg){.src = s_layout.pages, .cap = CLI_NAME_MAX_LEN}));
    // no list
    TEST_ASSERT_TRUE(layout_read("{}", &s_layout, why, sizeof(why)));
    TEST_ASSERT_FALSE(s_layout.has_pages);
    TEST_ASSERT_EQUAL_STRING("", s_layout.pages);
}

void test_a_listings_title_past_its_room_shows_cut_to_it(void)
{
    static char s_text[CLI_PATH_MAX_LEN * 2u];
    VerbaLinea text = {s_text, sizeof(s_text), 0ULL};
    mmgr_line_put(&text, "{\"title\":\"");
    for (unsigned int at = 0u; at < CLI_PATH_MAX_LEN + 10u; at += 1u)
    {
        mmgr_line_ch(&text, 't');
    }
    mmgr_line_put(&text, "\",\"lines\":[],\"tab\":4}");
    (void)mmgr_line_finish(&text);
    unsigned int read = CLI_JSON_NONE;
    const CliJson *const json = cli_unity_parsed(s_text, text.at, &read);
    char why[256];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    CliPrintListing *listing = NULL;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_print_json.listing_read, CliPrintJsonCfg, .json = json, .node = read,
                                .listing_pointer = &listing, .err_msg = &err_msg));
    TEST_ASSERT_EQUAL_UINT64(CLI_PATH_MAX_LEN - 1u,
                             cellul.len(&(CatenaFinitaCfg){.src = listing->title, .cap = CLI_PATH_MAX_LEN}));
}
