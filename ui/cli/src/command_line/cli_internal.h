// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// cli_internal.h: what the modules of the command line share. The platform calls that it builds on, the records that
// they take, and its bounds come from system_calls.h and bounds.h. Also the functions that one module reads from
// another
#ifndef CLI_INTERNAL_H
#define CLI_INTERNAL_H
#include "../../../../includes/system_calls/system_calls.h"
#include "../../../../includes/bounds/bounds.h"
#include "../../../../includes/file_defs/ksg/ksg_writing.h"
#include "../../../../includes/platform/platform_internal.h"
#include "../../../../includes/ticket_order/ticket_order.h"
#include "../../../query/src/query_internal.h"
#include "../../../../includes/callback_cfg/callback_cfg.h"
#include "embed_dispatch_layout.h"
#include "embed_ticket_ring.h"

// orior's version
#define CLI_VERSION "1.10.0"

// A folder or file mounted beside the tree, under its name
typedef struct
{
    char name[CLI_NAME_MAX_LEN];
    char path[CLI_PATH_MAX_LEN];
} CliMount;

// the max words of one command that a program runs with
#define CLI_WORDS_MAX 512u

// the max bytes that the words of one command take
#define CLI_WORDS_TEXT (1u << 16u)

// The words of one command that a program runs with, NULL after the last, and the bytes that they take. `full` is 1
// where a word did not fit
typedef struct
{
    const char *word_text[CLI_WORDS_MAX + 1u];
    unsigned int count;
    char text[CLI_WORDS_TEXT];
    unsigned int used;
    int full;
} CliWords;

// `word` put after the words so far (cli_words.c)
void cli_words_append(const CliWordsWordsCtx *args);

// A place of the ring `ring` taken for a holder, on a ring with no consumer in ticket order. The places' records lie in
// `records`, `record_bytes` each, one for each place. The call takes the next tickets, one lap of the ring at most. The
// grant of a ticket lands on a zero or released place, and fails on a place that a holder has. The caller pushes the
// record of the place that the grant lands on, and pops it as its holder. Returns the index of the place with its
// stamp in `stamp_out`, or the place count where a holder has each place
EMBED_INLINE unsigned int cli_ticket_place_taken(EmbedTicketRing *ring, EmbedTurnstiles *turnstiles,
                                                 embed_atomic_u32 *next, unsigned char *records,
                                                 unsigned long long record_bytes, embed_word *stamp_out)
{
    // Explicit cast narrows the place count, at max 2^31, to the width of an index
    const unsigned int lap = (unsigned int)(ring->mask + 1u);
    for (unsigned int tried = 0u; tried < lap; tried += 1u)
    {
        const embed_u32 ticket =
            EMBED_CALL(embed_atomic_u32_table.fetch_add, EmbedAtomicU32FetchAddCfg, .word = next, .value = 1u);
        const embed_u64 stamp = EMBED_CALL(embed_ticket_stamp, EmbedTicketStampCfg, ticket_order_epoch(), ticket);
        // Explicit cast carries the address of a local of this thread as the place that the passes enter at
        const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)&stamp;
        embed_u64 found = 0u;
        if (EMBED_CALL(embed_ticket_ring_pass_grant, EmbedTicketRingPassGrantCfg, turnstiles, address, ring, stamp,
                       &found))
        {
            // Explicit cast narrows the ticket's place, below the place count, to the width of an index
            const unsigned int place = (unsigned int)(ticket & ring->mask);
            unsigned char *const record = records + ((unsigned long long)place * record_bytes);
            void *popped = NULL;
            (void)EMBED_CALL(embed_ticket_ring_pass_push, EmbedTicketRingPassPushCfg, turnstiles, address, ring, stamp,
                             record, &found);
            (void)EMBED_CALL(embed_ticket_ring_pass_pop, EmbedTicketRingPassPopCfg, turnstiles, address, ring, stamp,
                             &popped, &found);
            *stamp_out = stamp;
            return place;
        }
    }
    return lap;
}

// The place of the stamp `stamp` given back: released once every pass that began before the release ends
EMBED_INLINE void cli_ticket_place_given(EmbedTicketRing *ring, EmbedTurnstiles *turnstiles, embed_word stamp)
{
    embed_u64 found = 0u;
    (void)EMBED_CALL(embed_ticket_ring_drain_release, EmbedTicketRingDrainReleaseCfg, turnstiles, ring, stamp, &found);
}

// The priority that a thread or a program starts at (PLATFORM_PRIORITY_WORK and the rest, platform.h). Thus what must
// not wait does not wait. What runs as the guest of the host gives the processor back when the host wants it. The own
// threads of the window, which answer it, run at the level of the process, and this does not set them.
//
// Work is that level, and the default: language servers, git, formatters. Run is above it: the writer of a run, and
// the channels that hand to it. A guest is below it: builds, tests, checkers, clones, installs and scans. Idle runs
// only in time that nothing else wants: caches warmed ahead. The process of a run is the program of the platform, and
// its settings are the settings of the platform

// a process started with `words`, the program first and NULL after the last, in `folder`. Its environment is that of
// this process with `settings` after, `count` of them, and its standard input is nothing. Where `detached`, it has no
// console of its own and a job of its own on Windows, and a process group of its own elsewhere. The return is 1, or 0
// with the reason. These calls go to the programs of the platform (cli_programs.c)
int cli_spawn(const CliWordsErrMsgCtx *args);
// a process started as cli_spawn starts one, at `priority`, one of PLATFORM_PRIORITY_WORK and the rest; cli_spawn
// starts one at work
int cli_spawn_as(const CliWordsErrMsgCtx *args);
// a process started as cli_spawn starts one, with its standard input a pipe that this process feeds through `in`, at
// work
int cli_spawn_feed(const CliWordsErrMsgCtx *args);
// the same, at `priority`
int cli_spawn_piped_as(const CliWordsErrMsgCtx *args);

// the bytes that a write of a file goes in: one view of the Windows cache manager, VACB_MAPPING_GRANULARITY in ntifs.h.
// The write goes at an offset that is a whole number of them, each a whole number of 4 KiB pages
#define CLI_STAGE_BYTES (256u << 10u)

_Static_assert((CLI_STAGE_BYTES % 4096u) == 0u, "CLI_STAGE_BYTES is a whole number of 4 KiB pages");
_Static_assert(((256u << 10u) % CLI_STAGE_BYTES) == 0u, "CLI_STAGE_BYTES divides the cache manager's 256 KiB view");

_Static_assert(CLI_PATH_MAX_LEN <= KSG_PATH_MAX_LEN, "a path of the command line's fits a sealed writer's");

// a line over `stage`, which has room for `CLI_STAGE_BYTES + 1`, and hands each whole stage to the file begun
// (file_writing.c)
VerbaLinea cli_file_line(const CliFileStageCtx *args);
// the last bytes of the line, passed to the file. The call puts the file in place where every byte went, and takes it
// away where one did not. The return is 1, or 0 where it did not put it in place
int cli_file_line_end(const CliLineCtx *args);

// the file or folder at `from`, moved to `to`, with a file there replaced. The return is what the move came to
// (system_calls.c, through the calls of the platform)
int cli_move(const CliErrMsgFromCtx *args);
// `size` bytes of `bytes`, written at the end of the file at `path`. Where `fresh` is 1, the call first makes the file
// again, empty. Where it is 0, the file must be there already. The return is 1, or 0 where the write failed
int cli_file_append(const CliPathBytesCtx *args);

// the records of the calls, and the tables that reach them. They use the types above, and so they come after them
#include "cli_internal_calls.h" // NOSONAR

#endif
