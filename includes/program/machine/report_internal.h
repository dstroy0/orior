// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// report_internal.h: what report_file.c and report_page.c share
#ifndef REPORT_INTERNAL_H
#define REPORT_INTERNAL_H
#include "embed_dispatch_layout.h"
#include "report.h"

typedef struct MachineReportCtx MachineReportCtx;

// a report's category as the template's dropdown names it, "unknown" for any other
const char *report_category_get(const MachineReportCtx *args);
// the issue's body, as the template's form arranges the text in it, with its fingerprint `print` last, into `out`
// (report_page.c)
void report_body(const MachineReportCtx *args);

struct MachineReportCtx
{
    const Report *report;
    const char *root;
    const char *print;
    VerbaLinea *out;
};

typedef struct
{
    const char *(*category_get)(const MachineReportCtx *args);
    void (*body)(const MachineReportCtx *args);
} ReportNs;
EMBED_TABLE_LAYOUT(ReportNs, category_get, body);
EMBED_TABLE_STORAGE ReportNs report_internal EMBED_UNUSED = {
    .category_get = report_category_get,
    .body = report_body,
};

#endif
