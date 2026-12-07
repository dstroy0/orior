// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// rings.h: the one aligned block that every ring of the process puts its bytes in. A ring's record is its module's,
// settled by the linker. Its bytes are a part of this block, each part on a CLI_RINGS_ALIGN boundary, with the size
// that the module's own counts give. Nothing of a ring comes from the shared cells. Thus no ring punches a hole in the
// persistent tier (rings.c)
#ifndef CLI_RINGS_H
#define CLI_RINGS_H
#include "embed_dispatch_layout.h"

typedef struct CliRingsPartCfg CliRingsPartCfg;

// the boundary each part starts on, and `bytes` rounded up to it
#define CLI_RINGS_ALIGN 64ULL
#define CLI_RINGS_ALIGNED(bytes_)                                                                                      \
    ((((unsigned long long)(bytes_)) + CLI_RINGS_ALIGN - 1ULL) & ~(CLI_RINGS_ALIGN - 1ULL))

// the parts:
//
// - the notices' list, the comms channels' last messages, and the debug console's lines.
// - the run's kept errors, the Run pane's lines and its reports' places, and the runner's lines.
// - the servers' jobs places, the interface's client and joined places, and the debug adapter's queue places.
// - the reach interface's places, and the check's two rings' places.
// - the pair answers' places, the hover answers' places, and the view's events, orders, maps and map places.
// - the places of the text that the terminal prints, and the hints' answers' places.
#define CLI_RINGS_PARTS(part_)                                                                                         \
    part_(NOTICES) part_(COMMS) part_(DEBUG_CONSOLE) part_(REPORT_ERRORS) part_(JOB_RUNS) part_(JOB_RUNS_REPORTS)      \
        part_(RUNNER_LINES) part_(SERVERS_JOBS) part_(INTERFACE_CLIENTS) part_(INTERFACE_JOINED) part_(DAP)            \
            part_(REACH) part_(SERVERS_CHECK) part_(VIEW_PAIRS) part_(HOVER_ANSWERS) part_(VIEW)                       \
                part_(TERMINAL_PRINTED) part_(HINTS_ANSWERS)
#define CLI_RINGS_PART_NAMED(name_) CLI_RINGS_##name_,
enum
{
    CLI_RINGS_PARTS(CLI_RINGS_PART_NAMED) CLI_RINGS_COUNT
};

// the bytes of part `part`, where they lie in the block
unsigned char *cli_rings_part(const CliRingsPartCfg *args);
// how many bytes the part has
unsigned long long cli_rings_bytes(const CliRingsPartCfg *args);
// every ring record that holds its places by pointer, set over its part as the pool begins, before any thread takes a
// ticket
void cli_rings_positioned(void);

struct CliRingsPartCfg
{
    unsigned int part;
};

typedef struct
{
    unsigned char *(*part)(const CliRingsPartCfg *args);
    unsigned long long (*bytes)(const CliRingsPartCfg *args);
    void (*positioned)(void);
} CliRingsNs;
EMBED_TABLE_LAYOUT(CliRingsNs, part, bytes, positioned);
EMBED_TABLE_STORAGE CliRingsNs cli_rings EMBED_UNUSED = {
    .part = cli_rings_part,
    .bytes = cli_rings_bytes,
    .positioned = cli_rings_positioned,
};

#endif
