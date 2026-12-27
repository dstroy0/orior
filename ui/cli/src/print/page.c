// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// page.c: the read of a listing, the page that it prints on, and the layout of the listing in pages. Each line has its
// number, and a long line goes on under itself
#include "../../../../includes/base/arith/arith.h"
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/regexp/regexp.h"
#include "../../../../includes/text/text.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "embed_types.h"
#include "print.h"

// The listing, its layout and the characters that the code arranges a run from, sized to the longest run: the work
// state. A job of the print ring sets it up with its lists, cells of their own at their max. The job gives every one
// back as it ends
typedef struct
{
    CliPrintListing listing;
    CliPrintLaid positioned;
    unsigned int *characters;
    unsigned int characters_capacity;
} CliPrintWorkState;

// the work state, EMBED_NULL outside a job of the print ring
static CliPrintWorkState *s_work_state;

void cli_print_alloc(void)
{
    const unsigned long long line_bytes = (unsigned long long)CLI_PRINT_LINES * EMBED_SIZEOF(CliPrintLine);
    const unsigned long long run_bytes = (unsigned long long)CLI_PRINT_RUNS * EMBED_SIZEOF(CliPrintRun);
    const unsigned long long row_bytes = (unsigned long long)CLI_PRINT_ROWS * EMBED_SIZEOF(CliPrintRow);
    const unsigned long long piece_bytes = (unsigned long long)CLI_PRINT_PIECES * EMBED_SIZEOF(CliPrintPiece);
    const unsigned long long character_bytes = (unsigned long long)CLI_PRINT_CHARACTERS * EMBED_SIZEOF(unsigned int);
    const unsigned long long list_bytes = line_bytes + run_bytes + row_bytes + piece_bytes + character_bytes;
    // the work state and its lists belong to the printer for the whole print, at their max. They lie outside the pool
    // because there they punch no hole in the persistent tier
    static CliPrintWorkState s_state;
    static char s_lists[((unsigned long long)CLI_PRINT_LINES * EMBED_SIZEOF(CliPrintLine)) +
                        ((unsigned long long)CLI_PRINT_RUNS * EMBED_SIZEOF(CliPrintRun)) +
                        ((unsigned long long)CLI_PRINT_ROWS * EMBED_SIZEOF(CliPrintRow)) +
                        ((unsigned long long)CLI_PRINT_PIECES * EMBED_SIZEOF(CliPrintPiece)) +
                        ((unsigned long long)CLI_PRINT_CHARACTERS * EMBED_SIZEOF(unsigned int)) +
                        (2ULL * CLI_PRINT_TEXT)];
    s_work_state = &s_state;
    char *const cell = s_lists;
    memor.set(&(MemoriaCfg){.dst = s_work_state, .val = 0, .bytes = EMBED_SIZEOF(*s_work_state)});
    s_work_state->listing.line = (CliPrintLine *)(void *)cell;
    s_work_state->listing.lines_capacity = CLI_PRINT_LINES;
    s_work_state->listing.run = (CliPrintRun *)(void *)(cell + line_bytes);
    s_work_state->listing.runs_capacity = CLI_PRINT_RUNS;
    s_work_state->positioned.row = (CliPrintRow *)(void *)(cell + line_bytes + run_bytes);
    s_work_state->positioned.rows_capacity = CLI_PRINT_ROWS;
    s_work_state->positioned.piece = (CliPrintPiece *)(void *)(cell + line_bytes + run_bytes + row_bytes);
    s_work_state->positioned.pieces_capacity = CLI_PRINT_PIECES;
    s_work_state->characters = (unsigned int *)(void *)(cell + line_bytes + run_bytes + row_bytes + piece_bytes);
    s_work_state->characters_capacity = CLI_PRINT_CHARACTERS;
    s_work_state->listing.text = cell + list_bytes;
    s_work_state->listing.text_capacity = CLI_PRINT_TEXT;
    s_work_state->positioned.text = cell + list_bytes + CLI_PRINT_TEXT;
    s_work_state->positioned.text_capacity = CLI_PRINT_TEXT;
}

void cli_print_release(void)
{
    s_work_state = EMBED_NULL;
}

typedef struct
{
    CliPrintListing *listing;
    const char *text;
    unsigned long long length;
    int *full;
    const char *name;
    const char *word_text;
    const char **from;
    const char **to;
    const char *from_value;
    const char *to_value;
    unsigned long long max;
    unsigned long long *value;
    const CliPrintLayout *layout;
    int (*each)(const EachFromDashToCfg *args);
    void *context;
    char digit;
    CliPrintLaid *positioned;
    CliPrintRow *row;
    CliPrintPiece *piece;
    unsigned int character;
    const CliPrintListing *listing_read;
    const CliPrintRun *run;
    unsigned long long *column;
    unsigned long long columns;
    unsigned long long tab;
} PageCtx;
// `length` bytes of `text` stored among the listing's texts: where they start
EMBED_INLINE unsigned int json_tree_text_store(const PageCtx *args)
{
    int *full = args->full;
    if ((args->listing->text_used + args->length) > args->listing->text_capacity)
    {
        *full = 1;
        return 0u;
    }
    const unsigned int at = args->listing->text_used;
    memor.cpy(&(MemoriaCfg){.dst = args->listing->text + at, .src = args->text, .bytes = args->length});
    // the texts are below CLI_PRINT_TEXT, which an unsigned int counts
    args->listing->text_used += (unsigned int)args->length;
    return at;
}

int cli_print_listing_read(const CliPrintJsonCfg *args)
{
    CliPrintListing **listing = args->listing_pointer;
    if (s_work_state == EMBED_NULL)
    {
        mmgr_line_put(args->err_msg, command_line_message("page.not-enough-memory-read"));
        return 0;
    }
    CliPrintListing *const listing_at = &s_work_state->listing;
    int full = 0;
    unsigned int longest = 0u;
    listing_at->lines = 0u;
    listing_at->runs = 0u;
    listing_at->text_used = 0u;
    listing_at->tab = 4ULL;
    const char *const title =
        EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = args->json,
                   .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json,
                                      .object = args->node, .name = "title"),
                   .length_pointer = EMBED_NULL);
    // the title is for display alone, and a title past its room shows cut to it
    (void)cellul.copy(&(CatenaFinitaCfg){
        .dst = listing_at->title, .src = (title != EMBED_NULL) ? title : "", .cap = EMBED_SIZEOF(listing_at->title)});
    const unsigned int tab = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json,
                                        .object = args->node, .name = "tab");
    unsigned long long tab_value = 0ULL;
    if (EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = args->json, .node = tab,
                   .type = CFG_JSON_NUMBER))
    {
        const CfgJsonToken token = {CFG_JSON_NUMBER, args->json->node[tab].text,
                                    args->json->node[tab].text + args->json->node[tab].length, 0u, 0u};
        listing_at->tab = cfg_json_unsigned(args->json->text, &token, &tab_value) ? tab_value : listing_at->tab;
    }
    const unsigned int lines = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json,
                                          .object = args->node, .name = "lines");
    for (unsigned int item = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = args->json,
                                        .node = lines, .type = CFG_JSON_ARRAY)
                                 ? args->json->node[lines].first
                                 : JSON_NONE;
         item != JSON_NONE; item = args->json->node[item].next)
    {
        if (listing_at->lines >= listing_at->lines_capacity)
        {
            full = 1;
            break;
        }
        CliPrintLine *const line = &listing_at->line[listing_at->lines];
        const unsigned int number = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json,
                                               .object = item, .name = "number");
        unsigned long long value = 0ULL;
        line->numbered = 0;
        if (EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = args->json, .node = number,
                       .type = CFG_JSON_NUMBER))
        {
            const CfgJsonToken token = {CFG_JSON_NUMBER, args->json->node[number].text,
                                        args->json->node[number].text + args->json->node[number].length, 0u, 0u};
            line->numbered = cfg_json_unsigned(args->json->text, &token, &value);
        }
        line->number = value;
        line->first = listing_at->runs;
        line->runs = 0u;
        const unsigned int runs = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json,
                                             .object = item, .name = "runs");
        for (unsigned int run = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = args->json,
                                           .node = runs, .type = CFG_JSON_ARRAY)
                                    ? args->json->node[runs].first
                                    : JSON_NONE;
             run != JSON_NONE; run = args->json->node[run].next)
        {
            if (listing_at->runs >= listing_at->runs_capacity)
            {
                full = 1;
                break;
            }
            CliPrintRun *const run_at = &listing_at->run[listing_at->runs];
            unsigned long long length = 0ULL;
            unsigned long long color_length = 0ULL;
            const char *const text =
                EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = args->json,
                           .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json,
                                              .object = run, .name = "text"),
                           .length_pointer = &length);
            const char *const color =
                EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = args->json,
                           .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json,
                                              .object = run, .name = "color"),
                           .length_pointer = &color_length);
            run_at->text = EMBED_CALL(json_tree_text_store, PageCtx, .listing = listing_at,
                                      .text = (text != EMBED_NULL) ? text : "", .length = length, .full = &full);
            run_at->length = (unsigned int)length;
            longest = (run_at->length > longest) ? run_at->length : longest;
            run_at->color =
                EMBED_CALL(json_tree_text_store, PageCtx, .listing = listing_at,
                           .text = (color != EMBED_NULL) ? color : "", .length = color_length, .full = &full);
            run_at->color_length = (unsigned int)color_length;
            run_at->bold = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = args->json,
                                      .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                         .json_read = args->json, .object = run, .name = "bold"),
                                      .type = CFG_JSON_TRUE);
            run_at->italic = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = args->json,
                                        .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                           .json_read = args->json, .object = run, .name = "italic"),
                                        .type = CFG_JSON_TRUE);
            listing_at->runs += 1u;
            line->runs += 1u;
        }
        listing_at->lines += 1u;
    }
    // the characters of a run, a place for each byte of the longest run and its end
    full = full || ((longest + 1u) > s_work_state->characters_capacity);
    if (full)
    {
        mmgr_line_put(args->err_msg, command_line_message("page.listing-contains-more-than"));
        return 0;
    }
    *listing = listing_at;
    return 1;
}

int cli_print_layout_read(const CliPrintJsonNodeCfg *args)
{
    const char *const paper =
        EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = args->json,
                   .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json,
                                      .object = args->node, .name = "paper"),
                   .length_pointer = EMBED_NULL);
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->layout_out->paper,
                                         .src = (paper != EMBED_NULL) ? paper : "a4",
                                         .cap = EMBED_SIZEOF(args->layout_out->paper)});
    args->layout_out->landscape =
        EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = args->json,
                   .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json,
                                      .object = args->node, .name = "landscape"),
                   .type = CFG_JSON_TRUE);
    args->layout_out->gray =
        EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = args->json,
                   .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json,
                                      .object = args->node, .name = "gray"),
                   .type = CFG_JSON_TRUE);
    const char *const pages =
        EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = args->json,
                   .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json,
                                      .object = args->node, .name = "pages"),
                   .length_pointer = EMBED_NULL);
    // a list of pages cut short would print other pages
    if ((pages != EMBED_NULL) &&
        (cellul.len(&(CatenaFinitaCfg){.src = pages, .cap = EMBED_SIZEOF(args->layout_out->pages)}) ==
         EMBED_SIZEOF(args->layout_out->pages)))
    {
        mmgr_line_put(args->err_msg, command_line_message("page.pages-too-long"));
        return 0;
    }
    args->layout_out->has_pages = pages != EMBED_NULL;
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->layout_out->pages,
                                         .src = (pages != EMBED_NULL) ? pages : "",
                                         .cap = EMBED_SIZEOF(args->layout_out->pages)});
    const unsigned int copies = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json,
                                           .object = args->node, .name = "copies");
    unsigned long long value = 1ULL;
    if (EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = args->json, .node = copies,
                   .type = CFG_JSON_NUMBER))
    {
        const CfgJsonToken token = {CFG_JSON_NUMBER, args->json->node[copies].text,
                                    args->json->node[copies].text + args->json->node[copies].length, 0u, 0u};
        value = (cfg_json_unsigned(args->json->text, &token, &value) && (value <= 0xffffffffULL)) ? value : 1ULL;
    }
    // checked against the max 32 bits represent above
    args->layout_out->copies = (unsigned int)value;
    return 1;
}

// whether a name is `word` in ASCII's either case
EMBED_INLINE int cli_by_name(const PageCtx *args)
{
    return cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = args->word_text, .cap = POOL_BYTES, .ci = 1});
}

void cli_print_size(const CliPrintLayoutWidthCfg *args)
{
    float *width = args->width;
    float *height = args->height;
    const int character = EMBED_CALL(cli_by_name, PageCtx, .name = args->layout->paper, .word_text = "character");
    const float pixel_width = character ? 612.0f : 595.276f;
    const float high = character ? 792.0f : 841.89f;
    *width = args->layout->landscape ? high : pixel_width;
    *height = args->layout->landscape ? pixel_width : high;
}

const char *cli_print_media(const CliPrintLayoutCfg *args)
{
    return EMBED_CALL(cli_by_name, PageCtx, .name = args->layout->paper, .word_text = "character")
               ? "na_character_8.5x11in"
               : "iso_a4_210x297mm";
}

// The bytes from `from` to `to` trimmed of ASCII's spaces
EMBED_INLINE void cli_trim(const PageCtx *args)
{
    const char **from = args->from;
    const char **to = args->to;
    *from += EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = *from, .at = 0ULL,
                        .size = (unsigned long long)(*to - *from), .set = TEXT_WHITE);
    *to = *from + EMBED_CALL(text_at_size_classes.back_end, TextAtSizeClassesCfg, .text = *from,
                             .at = (unsigned long long)(*to - *from), .set = TEXT_WHITE);
}

// the whole number the bytes from `from` to `to` write, as an unsigned number reads, at max `max`: 1, or 0 where
// they write none
EMBED_INLINE int cli_parse(const PageCtx *args)
{
    const char *from = args->from_value;
    unsigned long long *value = args->value;
    from += ((from < args->to_value) && (from[0] == '+')) ? 1 : 0;
    if (from == args->to_value)
    {
        return 0;
    }
    unsigned long long total = 0ULL;
    for (const char *at = from; at < args->to_value; at += 1)
    {
        const unsigned long long digit = (unsigned long long)(at[0] - '0');
        // Explicit cast reads the byte as its code point
        if (!(ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)at[0]})) ||
            (total > ((args->max - digit) / 10ULL)))
        {
            return 0;
        }
        total = (total * 10ULL) + digit;
    }
    *value = total;
    return 1;
}

// each part of the pages named, between commas, passed its two ends and the place of its `-`, EMBED_NULL where it has
// none
EMBED_INLINE int executables_parts(const PageCtx *args)
{
    const char *from = args->layout->pages;
    const char *to = from + cellul.len(&(CatenaFinitaCfg){.src = from, .cap = POOL_BYTES});
    EMBED_CALL(cli_trim, PageCtx, .from = &from, .to = &to);
    if (!args->layout->has_pages || (from == to))
    {
        return -1;
    }
    const char *part = from;
    while (part <= to)
    {
        const char *end = part;
        end += EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = end, .at = 0ULL,
                          .size = (unsigned long long)(to - end), .set = ",");
        const char *start = part;
        const char *stop = end;
        EMBED_CALL(cli_trim, PageCtx, .from = &start, .to = &stop);
        const char *dash = start;
        dash += EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = dash, .at = 0ULL,
                           .size = (unsigned long long)(stop - dash), .set = "-");
        if (EMBED_CALL(args->each, EachFromDashToCfg, .context = args->context, .from = start,
                       .dash = (dash < stop) ? dash : EMBED_NULL, .to = stop))
        {
            return 1;
        }
        part = end + 1;
    }
    return 0;
}

static int cli_prints_part(const EachFromDashToCfg *args)
{
    const char *from = args->from;
    const char *to = args->to;
    const unsigned long long page = *(const unsigned long long *)args->context;
    if (args->dash == EMBED_NULL)
    {
        unsigned long long value = 0ULL;
        return EMBED_CALL(cli_parse, PageCtx, .from_value = from, .to_value = to, .max = ~0ULL, .value = &value) &&
               (value == page);
    }
    const char *low_from = from;
    const char *low_to = args->dash;
    const char *high_from = args->dash + 1;
    const char *high_to = to;
    EMBED_CALL(cli_trim, PageCtx, .from = &low_from, .to = &low_to);
    EMBED_CALL(cli_trim, PageCtx, .from = &high_from, .to = &high_to);
    unsigned long long low = 1ULL;
    unsigned long long high = ~0ULL;
    low = EMBED_CALL(cli_parse, PageCtx, .from_value = low_from, .to_value = low_to, .max = ~0ULL, .value = &low)
              ? low
              : 1ULL;
    high = EMBED_CALL(cli_parse, PageCtx, .from_value = high_from, .to_value = high_to, .max = ~0ULL, .value = &high)
               ? high
               : ~0ULL;
    return (page >= low) && (page <= high);
}

int cli_print_prints(const CliPrintCfg *args)
{
    unsigned long long page = args->page_u64;
    return EMBED_CALL(executables_parts, PageCtx, .layout = args->layout, .each = cli_prints_part, .context = &page) !=
           0;
}

// The ranges, stored as the read finds them
typedef struct
{
    int *low;
    int *high;
    unsigned int capacity;
    unsigned int count;
} CliRanges;

static int cli_range_part(const EachFromDashToCfg *args)
{
    const char *from = args->from;
    const char *to = args->to;
    CliRanges *const ranges = (CliRanges *)args->context;
    unsigned long long low = 0ULL;
    unsigned long long high = 0x7fffffffULL;
    if (args->dash == EMBED_NULL)
    {
        if (!EMBED_CALL(cli_parse, PageCtx, .from_value = from, .to_value = to, .max = 0x7fffffffULL, .value = &low))
        {
            return 0;
        }
        high = low;
    }
    else
    {
        const char *low_from = from;
        const char *low_to = args->dash;
        const char *high_from = args->dash + 1;
        const char *high_to = to;
        EMBED_CALL(cli_trim, PageCtx, .from = &low_from, .to = &low_to);
        EMBED_CALL(cli_trim, PageCtx, .from = &high_from, .to = &high_to);
        if (!EMBED_CALL(cli_parse, PageCtx, .from_value = low_from, .to_value = low_to, .max = 0x7fffffffULL,
                        .value = &low))
        {
            return 0;
        }
        high = EMBED_CALL(cli_parse, PageCtx, .from_value = high_from, .to_value = high_to, .max = 0x7fffffffULL,
                          .value = &high)
                   ? high
                   : 0x7fffffffULL;
    }
    if (ranges->count < ranges->capacity)
    {
        // each is below the max of an int, which the read checked
        ranges->low[ranges->count] = (int)low;
        ranges->high[ranges->count] = (int)high;
        ranges->count += 1u;
    }
    return 0;
}

unsigned int cli_print_ranges(const CliPrintLayoutLowCfg *args)
{
    CliRanges ranges = {args->low, args->high, args->capacity, 0u};
    EMBED_CALL(executables_parts, PageCtx, .layout = args->layout, .each = cli_range_part, .context = &ranges);
    return ranges.count;
}

void cli_print_color(const CliPrintTextCfg *args)
{
    const char *from = args->text;
    const char *to = args->text + args->length;
    EMBED_CALL(cli_trim, PageCtx, .from = &from, .to = &to);
    from += EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = from, .at = 0ULL,
                       .size = (unsigned long long)(to - from), .set = "#");
    const unsigned long long size = (unsigned long long)(to - from);
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        const unsigned long long place = 2ULL * at;
        const unsigned int high =
            (place + 1ULL < size) ? EMBED_CALL(text_byte.hex_digit, TextByteCfg, .byte = from[place]) : 16u;
        const unsigned int low =
            (place + 1ULL < size) ? EMBED_CALL(text_byte.hex_digit, TextByteCfg, .byte = from[place + 1u]) : 16u;
        // a byte is two hex digits, 0x22 where they are none
        args->rgb[at] = ((size >= 6ULL) && (high < 16u) && (low < 16u)) ? (unsigned char)((high << 4u) | low) : 0x22u;
    }
    if (args->gray)
    {
        const float level = arith_round_f32((0.2126f * (float)args->rgb[0]) + (0.7152f * (float)args->rgb[1]) +
                                            (0.0722f * (float)args->rgb[2]));
        // a lightness of three bytes is a byte
        args->rgb[0] = (unsigned char)level;
        args->rgb[1] = args->rgb[0];
        args->rgb[2] = args->rgb[0];
    }
}

// The end of the current piece where it holds text: it goes after the pieces of the row
EMBED_INLINE void cli_piece_append(const PageCtx *args)
{
    if (args->piece->length == 0u)
    {
        return;
    }
    if (args->positioned->pieces >= args->positioned->pieces_capacity)
    {
        args->positioned->full = 1;
        args->piece->length = 0u;
        return;
    }
    args->positioned->piece[args->positioned->pieces] = *args->piece;
    args->positioned->pieces += 1u;
    args->row->pieces += 1u;
    args->piece->text = args->positioned->text_used;
    args->piece->length = 0u;
}

// the current row after the rows, and a new row with no number after it
EMBED_INLINE void cli_row_append(const PageCtx *args)
{
    if (args->positioned->rows < args->positioned->rows_capacity)
    {
        args->positioned->row[args->positioned->rows] = *args->row;
        args->positioned->rows += 1u;
    }
    else
    {
        args->positioned->full = 1;
    }
    args->row->numbered = 0;
    args->row->number = 0ULL;
    args->row->first = args->positioned->pieces;
    args->row->pieces = 0u;
}

// one character after the current piece, in UTF-8 among the texts of the layout
EMBED_INLINE void cli_character_append(const PageCtx *args)
{
    unsigned int character = args->character;
    // a character is at max four bytes
    if ((args->positioned->text_used + 4u) > args->positioned->text_capacity)
    {
        args->positioned->full = 1;
        return;
    }
    VerbaLinea line = {args->positioned->text + args->positioned->text_used,
                       args->positioned->text_capacity - args->positioned->text_used, 0ULL};
    EMBED_CALL(line_character_internal.utf8_append, LineLetterCtx, .line = &line, .character = character);
    if (!mmgr_line_ok(&line))
    {
        args->positioned->full = 1;
        return;
    }
    // a character is at max four bytes
    args->positioned->text_used += (unsigned int)line.at;
    args->piece->length += (unsigned int)line.at;
}

// the columns of the line numbers of `listing_read`: the digits of the widest and two after them, none where no line
// has a number
EMBED_INLINE unsigned long long cli_number_columns(const PageCtx *args)
{
    unsigned long long widest = 0ULL;
    for (unsigned int at = 0u; at < args->listing_read->lines; at += 1u)
    {
        widest = (args->listing_read->line[at].numbered && (args->listing_read->line[at].number > widest))
                     ? args->listing_read->line[at].number
                     : widest;
    }
    unsigned long long digits = 0ULL;
    for (unsigned long long left = widest; left != 0ULL; left /= 10ULL)
    {
        digits += 1ULL;
    }
    return (widest == 0ULL) ? 0ULL : (digits + 2ULL);
}

// the character `character` after the current piece at `*column`. A tab is spaces to the next multiple of `tab`, a
// control character is nothing, else the character itself. The row breaks where it reaches `columns`
EMBED_INLINE void cli_character_positioned(const PageCtx *args)
{
    const unsigned int character = args->character;
    const int control = (character < 0x20u) || ((character >= 0x7fu) && (character <= 0x9fu));
    unsigned long long spaces = 1ULL;
    if (character == '\t')
    {
        spaces = args->tab - (*args->column % ((args->tab > 1ULL) ? args->tab : 1ULL));
    }
    else if (control)
    {
        spaces = 0ULL;
    }
    for (unsigned long long one = 0ULL; one < spaces; one += 1ULL)
    {
        if (*args->column == args->columns)
        {
            EMBED_CALL(cli_piece_append, PageCtx, .positioned = args->positioned, .row = args->row,
                       .piece = args->piece);
            EMBED_CALL(cli_row_append, PageCtx, .positioned = args->positioned, .row = args->row);
            *args->column = 0ULL;
            args->piece->column = 0ULL;
        }
        EMBED_CALL(cli_character_append, PageCtx, .positioned = args->positioned, .piece = args->piece,
                   .character = (character == '\t') ? ' ' : character);
        *args->column += 1ULL;
    }
}

// the run `run` of `listing_read` positioned as pieces after `row` from `*column`, in its color as `layout` prints it,
// bold or italic, each of its characters positioned in turn
EMBED_INLINE void cli_run_positioned(const PageCtx *args)
{
    const CliPrintRun *const run = args->run;
    CliPrintPiece piece;
    memor.set(&(MemoriaCfg){.dst = &piece, .val = 0, .bytes = EMBED_SIZEOF(piece)});
    EMBED_CALL(cli_print_text.color, CliPrintTextCfg, .text = args->listing_read->text + run->color,
               .length = run->color_length, .gray = args->layout->gray, .rgb = piece.color);
    piece.bold = run->bold;
    piece.italic = run->italic;
    piece.column = *args->column;
    piece.text = args->positioned->text_used;
    unsigned int *const characters = s_work_state->characters;
    const unsigned long long count =
        EMBED_CALL(regexp_text.characters, RegexpTextCfg, .text = args->listing_read->text + run->text,
                   .size = run->length, .characters = characters, .capacity_u64 = s_work_state->characters_capacity);
    for (unsigned long long at = 0ULL; at < count; at += 1ULL)
    {
        EMBED_CALL(cli_character_positioned, PageCtx, .positioned = args->positioned, .row = args->row, .piece = &piece,
                   .character = characters[at], .column = args->column, .columns = args->columns, .tab = args->tab);
    }
    EMBED_CALL(cli_piece_append, PageCtx, .positioned = args->positioned, .row = args->row, .piece = &piece);
}

const CliPrintLaid *cli_print_position_out(const CliPrintLayoutListingOutCfg *args)
{
    CliPrintLaid *const positioned = &s_work_state->positioned;
    positioned->rows = 0u;
    positioned->pieces = 0u;
    positioned->text_used = 0u;
    positioned->full = 0;
    float width = 0.0f;
    float height = 0.0f;
    EMBED_CALL(cli_print_layout_width.size, CliPrintLayoutWidthCfg, .layout = args->layout, .width = &width,
               .height = &height);
    positioned->number_columns = EMBED_CALL(cli_number_columns, PageCtx, .listing_read = args->listing);
    // a page's columns and rows are whole and not negative, the floor of what fits
    const unsigned long long fit =
        (unsigned long long)arith_floor_f32((width - (2.0f * CLI_PRINT_MARGIN)) / CLI_PRINT_ADVANCE);
    const unsigned long long left = (fit > positioned->number_columns) ? (fit - positioned->number_columns) : 0ULL;
    const unsigned long long columns = (left > 8ULL) ? left : 8ULL;
    const unsigned long long rows =
        (unsigned long long)arith_floor_f32((height - (2.0f * CLI_PRINT_MARGIN)) / CLI_PRINT_LEADING);
    // a page contains far fewer rows than an unsigned int counts
    positioned->rows_per_page = (rows > 1ULL) ? (unsigned int)rows : 1u;
    const unsigned long long tab = args->listing->tab;
    for (unsigned int index = 0u; index < args->listing->lines; index += 1u)
    {
        const CliPrintLine *const line = &args->listing->line[index];
        CliPrintRow row = {line->numbered, line->number, positioned->pieces, 0u};
        unsigned long long column = 0ULL;
        for (unsigned int each = 0u; each < line->runs; each += 1u)
        {
            EMBED_CALL(cli_run_positioned, PageCtx, .listing_read = args->listing,
                       .run = &args->listing->run[line->first + each], .layout = args->layout, .positioned = positioned,
                       .row = &row, .column = &column, .columns = columns, .tab = tab);
        }
        EMBED_CALL(cli_row_append, PageCtx, .positioned = positioned, .row = &row);
    }
    positioned->pages = (positioned->rows + positioned->rows_per_page - 1u) / positioned->rows_per_page;
    return positioned;
}
