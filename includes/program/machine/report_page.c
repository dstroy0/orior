// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// report_page.c: a report's new-issue page with the template's fields filled in. Also the issue's body, as the
// template's form arranges the text in it
#include "../../base/system_calls/command_line_base.h"
#include "../../text/text.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "embed_types.h"
#include "report_internal.h"

// the template a report fills, under .github/ISSUE_TEMPLATE
static const char s_template[] = "bug_report.yml";

const char *report_category_get(const MachineReportCtx *args)
{
    return EMBED_CALL(report_category_text.category_know, ReportCategoryTextCfg, .category = args->report->category)
               ? args->report->category
               : "unknown";
}

typedef struct
{
    const char *root;
    const char *program;
    VerbaLinea *out;
    const char *text;
    unsigned long long length;
} ReportPageCtx;
// the name of the program with the version, and the commit and changes of the tree where it is orior's own, into `out`
static void machine_version(const ReportPageCtx *args)
{
    mmgr_line_put(args->out, args->program);
    mmgr_line_put(args->out, " " VERSION);
    if (args->root == EMBED_NULL)
    {
        return;
    }
    const char *const commit[5] = {"git", "rev-parse", "--short=10", "HEAD", EMBED_NULL};
    const char *const status[5] = {"git", "status", "--porcelain", "--untracked-files=no", EMBED_NULL};
    RunResult *const run_result = run_result_alloc();
    char why[NAME_MAX_LEN];
    VerbaLinea unstarted = {why, EMBED_SIZEOF(why), 0ULL};
    if (EMBED_CALL(words_internal.run, WordsCtx, .words = commit, .folder = args->root, .settings = EMBED_NULL,
                   .count = 0u, .run_result = run_result, .err_msg = &unstarted) &&
        (run_result->code == 0LL))
    {
        const char *from = run_result->out;
        const char *to = run_result->out + run_result->out_size;
        from += EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = from, .at = 0ULL,
                           .size = (unsigned long long)(to - from), .set = TEXT_WHITE);
        to = from + EMBED_CALL(text_at_size_classes.back_end, TextAtSizeClassesCfg, .text = from,
                               .at = (unsigned long long)(to - from), .set = TEXT_WHITE);
        char short_commit[64];
        VerbaLinea line = {short_commit, EMBED_SIZEOF(short_commit), 0ULL};
        mmgr_line_put_n(&line, from, (unsigned long long)(to - from));
        mmgr_line_finish(&line);
        unstarted.at = 0ULL;
        int changed = 0;
        if (EMBED_CALL(words_internal.run, WordsCtx, .words = status, .folder = args->root, .settings = EMBED_NULL,
                       .count = 0u, .run_result = run_result, .err_msg = &unstarted) &&
            (run_result->code == 0LL))
        {
            // a byte that is no blank in the status says the tree has changes
            changed = EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = run_result->out,
                                 .at = 0ULL, .size = run_result->out_size, .set = TEXT_WHITE) < run_result->out_size;
        }
        mmgr_line_put(args->out, " at ");
        mmgr_line_put(args->out, short_commit);
        mmgr_line_put(args->out, changed ? " with changes" : "");
    }
    EMBED_CALL(words_internal.run_result_free, WordsCtx, .run_result = run_result);
}

// this system and its processor, as Rust names them, into `out`
EMBED_INLINE void machine_system(const ReportPageCtx *args)
{
    mmgr_line_put(args->out, system_facts()->system_name);
    mmgr_line_ch(args->out, ' ');
    mmgr_line_put(args->out, system_facts()->rust_processor);
}

// a field of the issue's body: its text trimmed, or the template's word for none
EMBED_INLINE void machine_field(const ReportPageCtx *args)
{
    const char *text = args->text;
    const char *from = text;
    const char *to = text + cellul.len(&(CatenaFinitaCfg){.src = text, .cap = POOL_BYTES});
    from += EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = from, .at = 0ULL,
                       .size = (unsigned long long)(to - from), .set = TEXT_WHITE);
    to = from + EMBED_CALL(text_at_size_classes.back_end, TextAtSizeClassesCfg, .text = from,
                           .at = (unsigned long long)(to - from), .set = TEXT_WHITE);
    if (from == to)
    {
        mmgr_line_put(args->out, "_No response_");
    }
    else
    {
        mmgr_line_put_n(args->out, from, (unsigned long long)(to - from));
    }
}

void report_body(const MachineReportCtx *args)
{
    mmgr_line_put(args->out, "### Category\n\n");
    mmgr_line_put(args->out, report_internal.category_get(args));
    mmgr_line_put(args->out, "\n\n### What happened\n\n");
    EMBED_CALL(machine_field, ReportPageCtx, .out = args->out, .text = args->report->what);
    mmgr_line_put(args->out, "\n\n### Steps to reproduce\n\n");
    EMBED_CALL(machine_field, ReportPageCtx, .out = args->out, .text = args->report->steps);
    mmgr_line_put(args->out, "\n\n### Version\n\n");
    EMBED_CALL(machine_version, ReportPageCtx, .root = args->root, .program = args->report->program, .out = args->out);
    mmgr_line_put(args->out, "\n\n### System\n\n");
    EMBED_CALL(machine_system, ReportPageCtx, .out = args->out);
    mmgr_line_put(args->out, "\n\n### Logs\n\n");
    const char *from = args->report->logs;
    const char *to = args->report->logs + cellul.len(&(CatenaFinitaCfg){.src = args->report->logs, .cap = POOL_BYTES});
    from += EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = from, .at = 0ULL,
                       .size = (unsigned long long)(to - from), .set = TEXT_WHITE);
    to = from + EMBED_CALL(text_at_size_classes.back_end, TextAtSizeClassesCfg, .text = from,
                           .at = (unsigned long long)(to - from), .set = TEXT_WHITE);
    if (from == to)
    {
        mmgr_line_put(args->out, "_No response_");
    }
    else
    {
        mmgr_line_put(args->out, "```text\n");
        mmgr_line_put_n(args->out, from, (unsigned long long)(to - from));
        mmgr_line_put(args->out, "\n```");
    }
    mmgr_line_put(args->out, "\n\n<!-- orior-report ");
    mmgr_line_put(args->out, args->print);
    mmgr_line_put(args->out, " -->\n");
}

// `length` bytes of `text` written into `out` as an address's query writes them, characters, digits and `-_.~` as they
// are and every other byte as `%XX`
EMBED_INLINE void machine_encode(const ReportPageCtx *args)
{
    static const char s_hex[17] = "0123456789ABCDEF";
    for (unsigned long long at = 0ULL; at < args->length; at += 1ULL)
    {
        const unsigned char byte = (unsigned char)args->text[at];
        // Explicit cast reads the byte as its code point
        const int unreserved = ascii.in(&(AsciiCfg){.type = MMGR_ASCII_ALPHA, .byte = (embed_u8)byte}) ||
                               (ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)byte})) ||
                               (byte == '-') || (byte == '_') || (byte == '.') || (byte == '~');
        if (unreserved)
        {
            mmgr_line_ch(args->out, (char)byte);
        }
        else
        {
            mmgr_line_ch(args->out, '%');
            mmgr_line_ch(args->out, s_hex[byte >> 4u]);
            mmgr_line_ch(args->out, s_hex[byte & 0x0fu]);
        }
    }
}

// the length `length` bytes of `text` take encoded
EMBED_INLINE unsigned long long encoded_length(const ReportPageCtx *args)
{
    unsigned long long size = 0ULL;
    for (unsigned long long at = 0ULL; at < args->length; at += 1ULL)
    {
        const unsigned char byte = (unsigned char)args->text[at];
        // Explicit cast reads the byte as its code point
        const int unreserved = ascii.in(&(AsciiCfg){.type = MMGR_ASCII_ALPHA, .byte = (embed_u8)byte}) ||
                               (ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)byte})) ||
                               (byte == '-') || (byte == '_') || (byte == '.') || (byte == '~');
        size += unreserved ? 1ULL : 3ULL;
    }
    return size;
}

void report_page(const ReportRootOutCfg *args)
{
    char version[PATH_MAX_LEN];
    char system[NAME_MAX_LEN];
    VerbaLinea versioned = {version, EMBED_SIZEOF(version), 0ULL};
    VerbaLinea systems = {system, EMBED_SIZEOF(system), 0ULL};
    EMBED_CALL(machine_version, ReportPageCtx, .root = args->root, .program = args->report->program, .out = &versioned);
    mmgr_line_finish(&versioned);
    EMBED_CALL(machine_system, ReportPageCtx, .out = &systems);
    mmgr_line_finish(&systems);
    const char *const category = EMBED_CALL(report_internal.category_get, MachineReportCtx, .report = args->report);
    const char *const names[6] = {"title", "category", "what", "steps", "version", "system"};
    const char *const texts[6] = {args->report->title, category, args->report->what,
                                  args->report->steps, version,  system};
    const unsigned long long start = args->out->at;
    mmgr_line_put(args->out, "https://github.com/" REPORT_REPOSITORY "/issues/new?template=");
    mmgr_line_put(args->out, s_template);
    mmgr_line_put(args->out, "&labels=bug,");
    mmgr_line_put(args->out, category);
    unsigned long long without = args->out->at - start;
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        without += cellul.len(&(CatenaFinitaCfg){.src = names[at], .cap = POOL_BYTES}) + 2ULL +
                   EMBED_CALL(encoded_length, ReportPageCtx, .text = texts[at],
                              .length = cellul.len(&(CatenaFinitaCfg){.src = texts[at], .cap = POOL_BYTES}));
    }
    // the logs cut to three quarters of their characters at a time until the address fits within its limit
    unsigned long long logs = cellul.len(&(CatenaFinitaCfg){.src = args->report->logs, .cap = POOL_BYTES});
    while ((logs != 0ULL) &&
           ((without + 6ULL + EMBED_CALL(encoded_length, ReportPageCtx, .text = args->report->logs, .length = logs)) >
            REPORT_ADDRESS))
    {
        unsigned long long characters = 0ULL;
        for (unsigned long long at = 0ULL; at < logs; at += 1ULL)
        {
            characters += (((unsigned char)args->report->logs[at] & 0xc0u) != 0x80u) ? 1ULL : 0ULL;
        }
        const unsigned long long budget = (characters * 3ULL) / 4ULL;
        unsigned long long count = 0ULL;
        unsigned long long at = 0ULL;
        for (; at < logs; at += 1ULL)
        {
            const int starts = ((unsigned char)args->report->logs[at] & 0xc0u) != 0x80u;
            if (starts && (count == budget))
            {
                break;
            }
            count += starts ? 1ULL : 0ULL;
        }
        logs = at;
    }
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        if (texts[at][0] != '\0')
        {
            mmgr_line_ch(args->out, '&');
            mmgr_line_put(args->out, names[at]);
            mmgr_line_ch(args->out, '=');
            EMBED_CALL(machine_encode, ReportPageCtx, .out = args->out, .text = texts[at],
                       .length = cellul.len(&(CatenaFinitaCfg){.src = texts[at], .cap = POOL_BYTES}));
        }
    }
    if (logs != 0ULL)
    {
        mmgr_line_put(args->out, "&logs=");
        EMBED_CALL(machine_encode, ReportPageCtx, .out = args->out, .text = args->report->logs, .length = logs);
    }
}
