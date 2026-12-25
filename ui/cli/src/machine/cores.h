// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// cores.h: the machine's cores that orior's own work spreads over. That is every core that the machine has, less those
// kept for the reader. The call always keeps at least one for the reader, and at least one to work on (cores.c).
//
// The setting `cores-reserved` tells how many the reader keeps, one where nothing sets it. The reader can raise it in
// Preferences or in the settings file. A tree's file does not set it. The window gives it as it starts and as it
// changes. The command line reads it from the reader's settings at the first read.
#ifndef CORES_H
#define CORES_H
#include "../../../../includes/program/command_line/command_line_base.h"
#include "embed_dispatch_layout.h"

typedef struct CliCoresCfg CliCoresCfg;

// the setting's key, as settings.json stores it, and the fewest cores reserved for the reader
#define CLI_CORES_KEY "cores-reserved"

#define CLI_CORES_RESERVED_MIN 1u

// the cores that the machine has
unsigned int cli_cores_machine(void);
// `reserved` cores kept for the reader, CLI_CORES_RESERVED_MIN at the fewest
void cli_cores_reserve(const CliCoresCfg *args);
// the cores kept for the reader, as given or as the reader's settings set them
unsigned int cli_cores_on_reserve(void);
// the cores that orior's work may take: the machine's, less those kept, one at the fewest
unsigned int cli_cores_for_work(void);

struct CliCoresCfg
{
    unsigned int reserved;
};

typedef struct
{
    void (*reserve)(const CliCoresCfg *args);
} CliCoresNs;
EMBED_TABLE_LAYOUT(CliCoresNs, reserve);
EMBED_TABLE_STORAGE CliCoresNs cli_cores EMBED_UNUSED = {
    .reserve = cli_cores_reserve,
};

#endif
