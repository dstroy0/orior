// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gui_memory.h: the working set of the program, as the status bar shows it. The free pages of the cellblock go back to
// the system here. It is static state of gui_memory.c, one for each program (gui_memory.c)
#ifndef GUI_MEMORY_H
#define GUI_MEMORY_H
#include "embed_dispatch_layout.h"

typedef struct GuiMemoryCfg GuiMemoryCfg;

struct GuiMemoryCfg
{
    unsigned long long now_ms;
};

// the bytes of the working set at the last read
unsigned long long gui_memory_bytes(void);
// the time of the last input, as the release of the free pages waits for a rest
void gui_memory_input(void);
// The working set read. 1 where the readout shows a change, a tenth of a megabyte
int gui_memory_read(void);
// The free pages of the cellblock given back, and the telemetry of the pool logged, at most once in MEMORY_MS. A
// worker of a job ring makes the release, because the system can take seconds over the pages.
//
// The release runs only where the working set grew by MEMORY_GROWN after the last one. A working set that did not grow
// holds no pages that a take touched again. It also waits for MEMORY_MS without input: a take in use touches its pages
// again, and each page given back faults in once more
void gui_memory_release(const GuiMemoryCfg *args);

typedef struct
{
    unsigned long long (*bytes)(void);
    void (*input)(void);
    int (*read)(void);
    void (*release)(const GuiMemoryCfg *args);
} GuiMemoryNs;
EMBED_TABLE_LAYOUT(GuiMemoryNs, bytes, input, read, release);
EMBED_TABLE_STORAGE GuiMemoryNs gui_memory EMBED_UNUSED = {
    .bytes = gui_memory_bytes,
    .input = gui_memory_input,
    .read = gui_memory_read,
    .release = gui_memory_release,
};

#endif
