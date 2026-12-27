// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// cubin_run_internal.h: what the modules of the carrier share. They are its includes, and the bounds of a container, a
// launch and a question. Also the driver, the telemetry, the events and the shape of a launch. Last, the state the
// carrier maintains through a round, and the functions one module reads from another.
#ifndef CUBIN_RUN_INTERNAL_H
#define CUBIN_RUN_INTERNAL_H
#include "../../../../../../includes/file_defs/qry/writer/qry_member.h"
#include "../../../../../../includes/platform/platform_device.h"
#include "../cubin_safe.h"
#include "../cubin_write.h"
#include "../sass_assemble.h"
#include "../sass_machine.h"
#include "verba_scribo/verba_linea.h"

// the max bytes a container and its code take, and the longest line of the cases
#define CUBIN_RUN_BYTES 262144u

#define CUBIN_RUN_LINE 1024u

// the words of a case and of an answer, and the arity of the stick. Then the threads that a block runs where the
// question names no shape of its own
#define CUBIN_RUN_IN_WORDS 8u

#define CUBIN_RUN_OUT_WORDS 2u

// the room that each thread gets to write its answer in, as many words as a case. Then the byte that fills that room
// before a launch. Thus the words that the kernel wrote show apart from the words that it did not
#define CUBIN_RUN_OUT_ROOM CUBIN_RUN_IN_WORDS

#define CUBIN_RUN_FILL 0xffu

#define CUBIN_RUN_FILL_WORD (CUBIN_RUN_FILL * 0x01010101u)

#define CUBIN_RUN_THREADS 256u

// the place among the launch's parameters the count is at, in bytes: past the cases' address and the records',
// the kernel's (in, out, count)
#define CUBIN_RUN_COUNT_PLACE (2u * (unsigned int)EMBED_SIZEOF(void *))

// the place of the shared region's address among the launch's parameters, in bytes. It is the fourth parameter, past
// the count. The container declares it at eight bytes (container_check)
#define CUBIN_RUN_SHARED_PLACE (3u * (unsigned int)EMBED_SIZEOF(void *))

// the max threads one launch gives a case each, and the max cases a question gives: every case is a thread's
#define CUBIN_RUN_THREADS_MAX (1u << 20u)

// the exits a question's code contains at max
#define CUBIN_RUN_EXITS 256u

// the run tables of the gate verdicts and the carrier launches (verdicts.oracle.tsv, launches.oracle.tsv). Then what
// came of a launch, the outcome of its row
#define CUBIN_RUN_VERDICTS "verdicts"

#define CUBIN_RUN_LAUNCHES "launches"

// the longest name of the gated list, of the lessons or of the faulted table. The carrier keeps each to load it again
// each round
#define CUBIN_RUN_INPUT_NAME 256u

#define CUBIN_RUN_ANSWERED 0u

#define CUBIN_RUN_REFUSED 1u

#define CUBIN_RUN_FAULTED 2u

#define CUBIN_RUN_TIMED_OUT 3u

// the register count before the call reads it from the facts of the loaded kernel (platform_device_kernel_facts_read)
#define CUBIN_RUN_REGISTERS_UNREAD 0xffffffffu

// the statuses of the driver for memory that it could not allot, and for an error that it does not name. A cell of
// the pool that the platform refuses answers the first, and a crossing that the platform refuses the second
#define CUBIN_RUN_STATUS_OUT_OF_MEMORY 2

#define CUBIN_RUN_STATUS_UNKNOWN 999

// a status of the driver, as the platform gives it
typedef int CubinRunStatus;

// how the carrier launches a question: the threads of a block and the blocks of a launch. Then the bytes of the
// region that every thread can reach, the fourth parameter. 0 gives no region, and the parameter is then 0
typedef struct
{
    unsigned int threads;
    unsigned int blocks;
    unsigned int shared;
} CubinRunShape;

// the lines of a channel input: its blob in the run, read in place
typedef struct
{
    const unsigned char *bytes;
    unsigned long long size;
    unsigned long long at;
} CubinRunLines;

// the max lines of a list, a question each, as many as a round of the run channel puts (RUN_QUESTIONS_MAX)
#define CUBIN_RUN_LIST_MAX 65536u

// a line of a list, `<code> <registers> <cases> <answers> <probe> [<launches>]`. The carrier reads no word past the
// launches
typedef struct
{
    char code_path[CUBIN_RUN_LINE];
    char cases_path[CUBIN_RUN_LINE];
    char answers_path[CUBIN_RUN_LINE];
    unsigned int registers;
    unsigned int place;
    unsigned int launches;
} CubinRunListLine;

// the event type that the program registers and reads the Xid critical errors under
#define CUBIN_RUN_XID 0x0000000000000008ULL

#define CUBIN_RUN_EVENTS_WAIT_MILLISECONDS 1000u

// the Xid critical errors that the part stamped against the last launch: the datum of each, and its Xid. Each has the
// text that the driver wrote of it where the log of the system records one. The program stores them for the account
// of a panic by the listener (cubin_run_refusal_written), as many as CUBIN_RUN_XID_MAX, and the count of all
#define CUBIN_RUN_XID_MAX 16u

#define CUBIN_RUN_XID_TEXT 192u

// the facets that a dry run pops out, each the object that a stage of the carry passes on. A person can examine any
// one of them with no part. The flags that set them come after --dry, and --full sets them all
#define CUBIN_FACET_QUERY 1u // --query: the query object, the whole code read back where our reader names it

#define CUBIN_FACET_GATE 2u // --gate-check: the safety word put on, and the verdict of cubin_safe on the code then

#define CUBIN_FACET_VENDOR 4u // --diff-output-against-vendor: the container after the safety word, written out

// the clocks of the carrier over a list. The call sums the nanoseconds of the host in each stage of a question over
// every question, and reports them as the list ends. The stages are these:
//
// - the inputs read
// - the container written, and read by the gate. The gate's clock is the sum of three parts. The first is the safety
//   word with the exits found. The second is the container written. The third is the rules of cubin_safe_image
// - the module loaded, and its function found
// - the memory allotted, filled, read back and given back
// - the launch between its events
// - the fault telemetry read
// - the rows and the answer passed
typedef struct
{
    unsigned long long input;
    unsigned long long gate;
    unsigned long long gate_word;
    unsigned long long gate_write;
    unsigned long long gate_rules;
    unsigned long long load;
    unsigned long long memory;
    unsigned long long launch;
    unsigned long long telemetry;
    unsigned long long passed;
} CubinRunClocks;

// the clock that the part named in its .ksc beside `machine_path`, opened through the listener. The return is 1 where
// the program reads its word from here on. It is 0 where the part names none, or the call cannot reach the listener
// (cubin_run_clock.c)
int cubin_run_clock_open(const char *machine_path);
// the clock's word read into `word`: 1, or 0 where no clock is open
int cubin_run_clock_read(unsigned int *word);
// the clock's offset into the aperture, 0 where none is open
unsigned int cubin_run_clock_offset(void);
void cubin_run_clock_close(void);
// The process as one job on the tessera daemon of the part (job.c). The return is 1 where the daemon admitted the job.
// Else it is 0, and a note gives the cause. The first call submits the job, and each later call finds it admitted. The
// release gives the job back at the end of the process, and does nothing where no job is under way.
//
// A carrier on standby (`standby` 1) waits at max CUBIN_RUN_STANDBY_WAIT_MICROSECONDS for the room of the part. It does
// not wait for an override of the budget. Thus it takes only the room that is free, and holds no place in the queue
int cubin_run_job_admitted(int standby);
void cubin_run_job_released(void);

#endif
