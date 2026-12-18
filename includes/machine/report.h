// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// report.h: error reports, filed as issues on orior's repository in the form its bug report template gives (report.c,
// report_file.c, report_page.c).
//
// A report goes through the reporter's own GitHub CLI where that CLI has a login, and files with no prompt under the
// reporter's account. Where it has none, the issue page opens in the browser with every field filled in, for the
// reporter to submit. A report whose error is already an open issue files nothing and answers with that issue.
//
// A report's category is the part of orior it is about. That is the library that the command line and the window are
// on, the command line, the window, or unknown.
//
// Before anything leaves the machine, the code strikes from it the reporter's home folder, the tree's path and the
// reporter's name in a path. Errors file on their own once the reporter confirms they can, and nothing files before the
// reporter answers. That setting goes in orior's own folder, and the window and the command line share it. The code
// asks the reporter once, with yes as the default answer. The Windows installer asks, or else the first run asks, in
// the window or at the terminal. One error files once a run, and a run files at max five on its own.
#ifndef REPORT_H
#define REPORT_H
#include "../command_line/command_line_base.h"
#include "embed_dispatch_layout.h"

typedef struct ReportCategoryCfg ReportCategoryCfg;
typedef struct ReportRootCfg ReportRootCfg;
typedef struct ReportCategoryTextCfg ReportCategoryTextCfg;
typedef struct ReportRootOutCfg ReportRootOutCfg;
typedef struct ReportTextCfg ReportTextCfg;
typedef struct ReportErrMsgCfg ReportErrMsgCfg;
typedef struct ReportOnCfg ReportOnCfg;
typedef struct ReportCfg ReportCfg;

// the repository that the reports go to as issues
#define REPORT_REPOSITORY "dstroy0/orior"

// the longest a filled-in issue page's address grows, which browsers and GitHub both read whole, with capacity past it
#define REPORT_ADDRESS 7000u

#define REPORT_URL 8192u
// the max errors of the run that the code keeps, and the segments of their ring, a power of two over them. Also the
// bytes that the ring's tokens take, the errors' part of the rings block
#define REPORT_RETAIN_MAX 20u
#define REPORT_RETAIN_RING 32u
#define REPORT_ERRORS_RING_BYTES ((unsigned long long)REPORT_RETAIN_RING * sizeof(const CarcerMovableEntry *))

// What a report contains: its category, its title, what happened, how to make it happen again, and the error's own text
typedef struct
{
    const char *category;
    const char *title;
    const char *what;
    const char *steps;
    const char *logs;
} Report;

// Where a report went: an issue filed for it, or an open issue that already contains its error. Or the filled-in page,
// opened for the reporter to submit
enum
{
    FILED_FILED,
    FILED_KNOWN,
    FILED_PAGE
};

typedef struct
{
    unsigned int type;
    char url[REPORT_URL];
} Filed;

// whether `category` is one the template's dropdown names: "library", "cli", "ui" or "unknown"
int report_category_know(const ReportCategoryTextCfg *args);
// whether errors file on their own: as the reporter answered, and not where the reporter did not answer yet (report.c)
int report_auto(void);
// whether the reporter answered (report.c)
int report_prompt(void);
// the question put to the reporter once at the terminal. That is only where the reporter did not answer yet, nothing
// turned reports off, and the run is at a terminal that can answer. Enter answers yes (report.c)
void report_prompt_once(void);
// the answer stored: 1, or 0 with why given (report.c)
int report_set_auto(const ReportOnCfg *args);
// the text `text` with the reporter's home folder, the tree's path and the reporter's name in a path struck, into
// `out`. The code strikes each with its slashes in either direction (report.c)
void report_scrub(const ReportTextCfg *args);
// a short name for an error that stays the same each time it happens, sixteen hex digits into `out`, sized for 17. That
// is its category and its text, with the numbers in it struck, hashed (report.c)
void report_fingerprint(const ReportCategoryTextCfg *args);
// an error stored among the run's recent ones, struck of what identifies the reporter (report.c)
void report_save(const ReportTextCfg *args);
// the run's recent errors, oldest first, into `out` (report.c)
void report_recent(const ReportRootOutCfg *args);
// the category of a panic, from where its backtrace first enters orior's own code (report.c)
const char *report_panic_category(const ReportCfg *args);
// the new-issue page with the template's fields filled in, into `out`. The code cuts its logs to bring the address
// within REPORT_ADDRESS (report_page.c)
void report_page(const ReportRootOutCfg *args);
// a page of orior's repository opened in the browser. The call refuses any other address (report_file.c)
int report_open_page(const ReportErrMsgCfg *args);
// the address `url` opened in the reader's browser, which starts outside orior's container. Thus it stays as impero
// ends (report_file.c)
int report_open_url(const ReportErrMsgCfg *args);
// a report filed. That is an issue, through the reporter's GitHub CLI where that CLI has a login, or nothing where its
// error is already an open issue. Else it is the filled-in page, opened (report_file.c)
void report_file(const ReportRootCfg *args);
// an error filed on its own: 1 where it went somewhere (report_file.c). That is where the reporter lets errors file,
// where it did not file this run, and where the run filed fewer than five
int report_error(const ReportCategoryCfg *args);

struct ReportCategoryCfg
{
    const char *category;
    const char *root;
    Filed *filed;
    const char *message;
    const char *detail;
};

struct ReportRootCfg
{
    const char *root;
    const Report *report;
    Filed *filed;
};

struct ReportCategoryTextCfg
{
    const char *category;
    const char *text;
    char *out_capacity;
};

struct ReportRootOutCfg
{
    const char *root;
    VerbaLinea *out;
    const Report *report;
};

struct ReportTextCfg
{
    const char *text;
    const char *root;
    VerbaLinea *out;
};

struct ReportErrMsgCfg
{
    VerbaLinea *err_msg;
    const char *url;
};

struct ReportOnCfg
{
    int on;
    VerbaLinea *err_msg;
};

struct ReportCfg
{
    const char *trace;
};

typedef struct
{
    int (*category_know)(const ReportCategoryTextCfg *args);
    void (*fingerprint)(const ReportCategoryTextCfg *args);
} ReportCategoryTextNs;
EMBED_TABLE_LAYOUT(ReportCategoryTextNs, category_know, fingerprint);
EMBED_TABLE_STORAGE ReportCategoryTextNs report_category_text EMBED_UNUSED = {
    .category_know = report_category_know,
    .fingerprint = report_fingerprint,
};

typedef struct
{
    int (*set_auto)(const ReportOnCfg *args);
} ReportOnNs;
EMBED_TABLE_LAYOUT(ReportOnNs, set_auto);
EMBED_TABLE_STORAGE ReportOnNs report_on EMBED_UNUSED = {
    .set_auto = report_set_auto,
};

typedef struct
{
    void (*scrub)(const ReportTextCfg *args);
    void (*save)(const ReportTextCfg *args);
} ReportTextNs;
EMBED_TABLE_LAYOUT(ReportTextNs, scrub, save);
EMBED_TABLE_STORAGE ReportTextNs machine_report_text EMBED_UNUSED = {
    .scrub = report_scrub,
    .save = report_save,
};

typedef struct
{
    void (*recent)(const ReportRootOutCfg *args);
    void (*page)(const ReportRootOutCfg *args);
} ReportRootOutNs;
EMBED_TABLE_LAYOUT(ReportRootOutNs, recent, page);
EMBED_TABLE_STORAGE ReportRootOutNs report_root_out EMBED_UNUSED = {
    .recent = report_recent,
    .page = report_page,
};

typedef struct
{
    const char *(*panic_category)(const ReportCfg *args);
} ReportNsTable;
EMBED_TABLE_LAYOUT(ReportNsTable, panic_category);
EMBED_TABLE_STORAGE ReportNsTable machine_report EMBED_UNUSED = {
    .panic_category = report_panic_category,
};

typedef struct
{
    int (*open_page)(const ReportErrMsgCfg *args);
    int (*open_url)(const ReportErrMsgCfg *args);
} ReportErrMsgNs;
EMBED_TABLE_LAYOUT(ReportErrMsgNs, open_page, open_url);
EMBED_TABLE_STORAGE ReportErrMsgNs report_err_msg EMBED_UNUSED = {
    .open_page = report_open_page,
    .open_url = report_open_url,
};

typedef struct
{
    void (*file)(const ReportRootCfg *args);
} ReportRootNs;
EMBED_TABLE_LAYOUT(ReportRootNs, file);
EMBED_TABLE_STORAGE ReportRootNs report_root EMBED_UNUSED = {
    .file = report_file,
};

typedef struct
{
    int (*error)(const ReportCategoryCfg *args);
} ReportCategoryNs;
EMBED_TABLE_LAYOUT(ReportCategoryNs, error);
EMBED_TABLE_STORAGE ReportCategoryNs report_category EMBED_UNUSED = {
    .error = report_error,
};

#endif
