// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// print_text.c: a file's text printed as a listing, a run a line in the text's color, as a PDF. The PDF goes to a file,
// or to a printer at an ipp:// address
#include "../../../../includes/base/job_ring/job_ring.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/program/command_line/command_line_base.h"
#include "../../../../includes/text/messages/messages.h"
#include "ipp.h"
#include "print.h"

// The most bytes that one line of the text takes in the JSON and in the PDF, apart from its own characters. The PDF
// writes its number and its text, each with a face, a place and a color. A line pays a share of the marks of its page
// too
#define PRINT_LINE_JSON 96ULL
#define PRINT_LINE_PDF 192ULL

typedef struct
{
    const CliPrintTextOutCfg *print;
    VerbaLinea *out;
} PrintTextCtx;

// The listing's and the layout's JSON written into `out`: `{"listing": {title, tab, lines}, "layout": {paper,
// landscape, gray, pages, copies}}`. Each line of the text is a line of the listing, its number counted from 1 and one
// run of its text
EMBED_INLINE void print_text_json(const PrintTextCtx *args)
{
    const CliPrintTextOutCfg *const print = args->print;
    VerbaLinea *const out = args->out;
    mmgr_line_put(out, "{\"listing\":{\"title\":");
    EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = out, .text = print->title,
               .length = cellul.len(&(CatenaFinitaCfg){.src = print->title, .cap = PATH_MAX_LEN}));
    mmgr_line_put(out, ",\"tab\":");
    mmgr_line_decimal(out, (print->tab != 0u) ? print->tab : 4u, 1u);
    mmgr_line_put(out, ",\"lines\":[");
    unsigned long long at = 0ULL;
    unsigned long long number = 1ULL;
    while (at < print->size)
    {
        const char *const end =
            cellul.chr(&(CatenaFinitaCfg){.src = print->text + at, .cap = print->size - at, .byte = '\n'});
        // a line end that chr finds lies inside the text
        const unsigned long long stop = (end != EMBED_NULL) ? (unsigned long long)(end - print->text) : print->size;
        // a carriage return before the line end is no part of the line
        const unsigned long long last = ((stop > at) && (print->text[stop - 1ULL] == '\r')) ? stop - 1ULL : stop;
        mmgr_line_put(out, (number > 1ULL) ? ",{\"number\":" : "{\"number\":");
        mmgr_line_decimal(out, number, 1u);
        mmgr_line_put(out, ",\"runs\":[{\"text\":");
        EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = out, .text = print->text + at,
                   .length = last - at);
        mmgr_line_put(out, ",\"color\":\"#000000\"}]}");
        at = stop + 1ULL;
        number += 1ULL;
    }
    mmgr_line_put(out, "]},\"layout\":{\"paper\":");
    EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = out,
               .text = (print->paper != EMBED_NULL) ? print->paper : "a4",
               .length = cellul.len(
                   &(CatenaFinitaCfg){.src = (print->paper != EMBED_NULL) ? print->paper : "a4", .cap = NAME_MAX_LEN}));
    mmgr_line_put(out, print->landscape ? ",\"landscape\":true" : ",\"landscape\":false");
    mmgr_line_put(out, print->gray ? ",\"gray\":true" : ",\"gray\":false");
    if ((print->pages != EMBED_NULL) && (print->pages[0] != '\0'))
    {
        mmgr_line_put(out, ",\"pages\":");
        EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = out, .text = print->pages,
                   .length = cellul.len(&(CatenaFinitaCfg){.src = print->pages, .cap = NAME_MAX_LEN}));
    }
    mmgr_line_put(out, ",\"copies\":");
    mmgr_line_decimal(out, (print->copies != 0u) ? print->copies : 1u, 1u);
    mmgr_line_put(out, "}}");
}

// The jobs that lay a listing out on the one layout that page.c stores. They run one at a time, on a claim and job
// ring of their own
static JobRing s_print_jobs = JOB_RING_INIT(s_print_jobs);

// One listing laid out: its tree and the root of it, the PDF and its pages, and the layout read. Then why it failed,
// and whether the job made the PDF
typedef struct
{
    const Json *json;
    unsigned int root;
    VerbaLinea *pdf_line;
    unsigned long long *pages;
    CliPrintLayout *layout;
    VerbaLinea *err_msg;
    int printed;
} CliPrintLaying;

// the listing and its layout read from the tree, and the PDF made from them, as a job of the print ring
static void print_laid_job(void *context)
{
    // Explicit cast reads the context as the listing laid out
    CliPrintLaying *const laying = (CliPrintLaying *)context;
    cli_print_alloc();
    CliPrintListing *listing = EMBED_NULL;
    if ((laying->root != JSON_NONE) &&
        EMBED_CALL(cli_print_json.listing_read, CliPrintJsonCfg, .json = laying->json,
                   .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = laying->json,
                                      .object = laying->root, .name = "listing"),
                   .listing_pointer = &listing, .err_msg = laying->err_msg))
    {
        if (!EMBED_CALL(cli_print_json_node.layout_read, CliPrintJsonNodeCfg, .json = laying->json,
                        .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = laying->json,
                                           .object = laying->root, .name = "layout"),
                        .layout_out = laying->layout, .err_msg = laying->err_msg))
        {
            cli_print_release();
            return;
        }
        cli_print_pdf(&(CliPrintLayoutListingOutCfg){
            .layout = laying->layout, .listing = listing, .out = laying->pdf_line, .pages = laying->pages});
        laying->printed = mmgr_line_ok(laying->pdf_line) && (laying->pdf_line->at != 0ULL);
        if (!laying->printed)
        {
            mmgr_line_put(laying->err_msg, command_line_message("print-text.not-enough-memory-pdf"));
        }
    }
    cli_print_release();
}

// the lines of the `size` bytes of `text`, one more than its line ends
static unsigned long long print_lines(const char *text, unsigned long long size)
{
    unsigned long long lines = 1ULL;
    const char *end = cellul.chr(&(CatenaFinitaCfg){.src = text, .cap = size, .byte = '\n'});
    while (end != EMBED_NULL)
    {
        lines += 1ULL;
        // a line end that chr finds lies inside the text
        const unsigned long long at = (unsigned long long)(end - text) + 1ULL;
        end =
            (at < size) ? cellul.chr(&(CatenaFinitaCfg){.src = text + at, .cap = size - at, .byte = '\n'}) : EMBED_NULL;
    }
    return lines;
}

int cli_print_document(const CliPrintTextOutCfg *args)
{
    // The JSON and the PDF, each in a cell of the temporary tier for this call alone. A quote can make a byte six. A
    // tab becomes spaces in the PDF, and a long line goes on in more rows, each with its marks
    const unsigned long long lines = print_lines(args->text, args->size);
    const unsigned long long json_bytes = (args->size * 6ULL) + (lines * PRINT_LINE_JSON) + 65536ULL;
    const unsigned long long pdf_bytes = (args->size * 8ULL) + (lines * PRINT_LINE_PDF) + (1ULL << 20u);
    char *const json_text = g_platform_guard->temporary_buf_alloc(json_bytes, g_print_owner);
    char *const pdf =
        (json_text != EMBED_NULL) ? g_platform_guard->temporary_buf_alloc(pdf_bytes, g_print_owner) : EMBED_NULL;
    if (pdf == EMBED_NULL)
    {
        g_platform_guard->buf_release(json_text, g_print_owner);
        mmgr_line_put(args->err_msg, command_line_message("print-text.not-enough-memory-print"));
        return 0;
    }
    VerbaLinea json_line = {json_text, json_bytes, 0ULL};
    EMBED_CALL(print_text_json, PrintTextCtx, .print = args, .out = &json_line);
    const unsigned long long json_length = mmgr_line_finish(&json_line);
    Json json;
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = &json, .node_json_node_pointer = EMBED_NULL,
               .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    const unsigned int root = (json_length != 0ULL)
                                  ? EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg,
                                               .json = &json, .text = json_text, .size = json_length, .nodes_more = 0u,
                                               .text_more = 0ULL, .err_msg = args->err_msg, .owner = g_print_owner)
                                  : JSON_NONE;
    VerbaLinea pdf_line = {pdf, pdf_bytes, 0ULL};
    unsigned long long pages = 0ULL;
    int printed = 0;
    CliPrintLayout layout;
    CliPrintLaying laying = {&json, root, &pdf_line, &pages, &layout, args->err_msg, 0};
    job_ring_run(&s_print_jobs, print_laid_job, &laying);
    printed = laying.printed;
    g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
    if (printed && (args->uri != EMBED_NULL) && (args->uri[0] != '\0'))
    {
        int id = 0;
        const CliIppJob job = {
            args->title,     "application/pdf", (args->copies != 0u) ? args->copies : 1u,
            args->landscape, args->gray,        cli_print_media(&(CliPrintLayoutCfg){.layout = &layout})};
        printed = cli_ipp_print(&(CliIppSizeErrMsgCfg){.uri = args->uri,
                                                       .document = (const unsigned char *)pdf,
                                                       .size = pdf_line.at,
                                                       .job = &job,
                                                       .id_pointer = &id,
                                                       .err_msg = args->err_msg});
    }
    else if (printed)
    {
        printed = EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = args->path,
                             .bytes = pdf, .size = pdf_line.at);
        if (!printed)
        {
            command_line_message_put(&(MessageCfg){.id = "deploy-tar.cannot-write",
                                                   .out = args->err_msg,
                                                   .names = (const char *const[]){"path"},
                                                   .values = (const char *const[]){args->path},
                                                   .count = 1u});
        }
    }
    if (args->pages_out != EMBED_NULL)
    {
        *args->pages_out = pages;
    }
    g_platform_guard->buf_release(pdf, g_print_owner);
    g_platform_guard->buf_release(json_text, g_print_owner);
    return printed;
}
