// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// cubin_run.c: a question carried to the part. The carrier puts its code in the container that the system accepted, and
// checks it against cubin_safe on the host. Then it runs it over its cases, a thread a case. This is the carrier of the
// run channel for a part behind NVIDIA's driver (run_channel.h).
//
// The carrier carries a question in a process of its own, and a part that refuses one takes only this process with it.
// With --list, it carries many untimed questions in one process, and opens the driver once. It answers each to its own
// blob as it carries it. A part that refuses one then takes the process with it. Every answer before it is already
// written, and the channel carries the questions after it again.
//
// With --follow, the carrier carries the list as with --list, and then passes the record QRY_ROUND_CARRIED to the run
// (qry_member.h). It stays, and reads the run for the next record of the list. That record is the next round. Each
// round, it loads the gated list and the lessons again.
//
// The record QRY_ROUND_END, or a writer that stops, ends it. A round that faulted the part or hung ends it as with
// --list. Thus one process, and one job of the part, carry every round.
//
//     orior_cubin_run <machine file> <layout> <code> <registers> <cases> <answers> <probe>
//                     [<launches> [<threads> <blocks> [<shared bytes>]]]
//
//     orior_cubin_run <machine file> <layout> --list <list>      a line a question: <code> <registers> <cases>
//                                                                <answers> <probe> [<launches>]
//
//     orior_cubin_run <machine file> <layout> --follow <list>    each round of the list
//
//     orior_cubin_run --dry <machine file> <layout> ...          either of the above, with the part taken out
//
// The carrier runs only where a writer of the run runs, the .qry that QRY names (qry_member.h). Every input named, the
// code, the cases, the list and the gated list, is the latest blob of that name in the run. Every answer, dry record
// and container goes to it, and a refusal is critical and on disk before the carrier goes on. The carrier writes no
// file. Where none runs, it carries nothing and exits 2, because the record of what the part got and of any fault would
// have nowhere to go.
//
// A dry run writes and gates every question as ever, and stops before the driver. Each question gets the answer
// `skipped dry, the part taken out`, and what it would pass the part goes to the blob dry.txt of the run
// (cubin_run_dry_written). Given the list that a dry run of the protocol writes (run_channel.h), it checks every
// question that the protocol put.
//
// After --dry come the facets. Each pops out one object of the carry, for a read off the part, and --full pops them
// all:
//   - `--query`: the query object. That is every place of the code, read back as our reader names it. It covers more
//     than the places that differ from the first question of the run.
//   - `--gate-check`: the safety word in place, and cubin_safe's verdict on what it then contains.
//   - `--diff-output-against-vendor`: the code after the safety word as it would reach the part, named as the answers
//     with .code. The cross reads it against the vendor's own disassembler. Our gate judges by operation key, and only
//     the vendor's reader knows a whole encoding illegal. With this facet alone, the carrier writes no dry.txt.
//
// The code is the machine code of the question, sixteen bytes an instruction. The container rows of the layout define
// the container (cubin_write.h), and the carrier puts the code, the registers and the exits in it. The cases are one a
// line, up to eight words in hex, with the words that a line leaves out zero. The kernel gets the arity of the stick:
// in, eight words a thread, out, room for eight words a thread, and the count of threads.
//
// The carrier reads the answers as the kernel wrote them. It reads how far apart the threads write, and how many words
// each writes, from where the part wrote. The answer of a case is the first two words that its thread wrote
// (cubin_run_answers_read). The launch goes in blocks of <threads>, <blocks> of them. Where the question names no
// shape, it goes in blocks of 256, as many as give every case a thread. Thread t gets case t of the cases taken round:
// the first threads answer the cases, and the rest repeat the work.
//
// The answers get one line:
//   - `answered <answer>...`: each case's two words as one value in hex, in the order of the cases.
//   - `registers <declared> <part>`: the registers that the kernel of the question declares, and the count that the
//     part reports for it through the facts of the kernel (platform_device_kernel_facts_read). The carrier reads that
//     off a loaded kernel, and does not probe it. It knows the register boundary with no query that walks up to it and
//     faults the part.
//   - `skipped <verdict> <name>`: cubin_safe blocked it from the part, and the driver never saw it.
//   - `skipped no vendor verdict`: a live run got no --gated file, and the vendor's reader never read this code for a
//     fault. The carrier blocks it from the part, and the cross must read it first (the safety airlock).
//   - `skipped <reason>`: the carrier could not write the container, or its launch gives the cases no thread each, or
//     more threads than a launch allows. The driver never saw it.
//   - `refused <error>`: the driver or the part would not take it.
//
// Every launch, the one that answers and each timed one, runs alone under cubin_safe's rule 7, between two events that
// the part stamps. The carrier reads its stop event, and does not wait on it. The read stops when the part reaches the
// event, when the driver gives an error, or when CUBIN_SAFE_LAUNCH_BOUND passes on the host's clock
// (cubin_run_bounded). The time between the events is the block latency of the launch. A launch that the driver times
// out, or one past the bound with its stop event unreached, gets the answer `refused CUDA_ERROR_LAUNCH_TIMEOUT`.
// Nothing launches after it in the process.
//
// After each launch, the carrier reads the fault telemetry of the part under cubin_safe's rule 8. That is the Xid
// critical errors that the management layer of the driver stamps. Where the system keeps a log of them, it is also
// every error that the display driver writes to the System log. Each Xid comes with its text (cubin_run_telemetry_open,
// cubin_run_telemetry_faulted). A launch that makes the part stamp one, or that the driver itself names a fault that
// corrupts the context, faulted the part. It gets the answer `refused`, and nothing launches after it in the process.
//
// This catches an out-of-range register before its fault storm reaches the watchdog of the system. That register faults
// in microseconds, and never trips the bound of rule 7.
//
// Given a count of launches, the carrier launches a question that answered that many times more, one at a time. A
// second line gives the block latencies of those launches summed, then the least and the max of them, the runs that P6
// reads (cubin_run_timed):
//
//     timed <launches> <nanoseconds> <least> <max>
//
// As a list or a round ends, the carrier reports where its time went, in one line of its own output. A carrier that
// follows puts the same line in the blob of QRY_ROUND_CARRIED. The line is:
// `carrier: <questions> questions; input, gate (word, write, rules), load, memory, launch, telemetry, passed`. That
// gives the seconds that each stage took, summed over the list (CubinRunClocks). The carrier allots the memory of the
// part for a launch, and the events that it runs between, once for the process. It keeps them at the largest that a
// question requires, and gives the module of a question back as it answers it.
//
// Each question that the gate reads is a row of the table of verdicts of the run, put past every rule or gated. Each
// launch is a row of its table of launches. Each row has its query as its key, the sequence of the code blob of the
// question in the run. The tables are verdicts.oracle.tsv and launches.oracle.tsv (qry_member.h).
//
// The carrier reaches the driver by name and by its own entry points, and compiles nothing against the toolchain of its
// vendor. Exit 0 where a line went out. Exit 2 where no writer of the run runs, or where the inputs, the machine or the
// driver were out of reach.
#include "../../../../../includes/base/error_frame/error_note.h"
#include "../../../../../includes/compute/transpiler/transpiler_driver_events/transpiler_driver_events_calls.h"
#include "../../../../../includes/file_defs/qry/writer/qry_member.h"
#include "../../../../../includes/file_defs/table_text/table_text.h"
#include "../../../../../includes/platform/platform.h"
#include "../../../../../includes/platform/platform_device.h"
#include "../../../../../includes/text/parsers/line_read.h"
#include "../../../../../includes/text/parsers/who.h"
#include "cubin_run/cubin_run_internal.h"
#include "cubin_safe.h"
#include "cubin_write.h"
#include "sass_assemble.h"
#include "sass_machine.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "endian/endian.h"
#include "memoria_operor/memoria_operor.h"
#include "verba_scribo/verba_linea.h"

static unsigned long long cubin_run_host_now(void);

// the device address of the cases that the last launch passed the kernel as its first parameter, 0 before a launch
// (cubin_run.c)
static unsigned long long cubin_run_cases_address(void);

static unsigned long long cubin_run_input(const char *name, unsigned char *bytes, unsigned long long room);
static unsigned long long cubin_run_code_read(const QryRecord *code);
static const QryRecord *cubin_run_latest(const char *name, unsigned long long *place);
// The list `name` read, each line parsed (cubin_run_list_line). One walk of the run finds the latest record of the code
// and the cases that each line names (qry_member_latest_named). The return is 1,
// or 0 where the list does not read, holds more than CUBIN_RUN_LIST_MAX lines, or names a blob past QRY_NAMED_MAX_LEN
static int cubin_run_list_read(const char *name);
// the code of the line `line` of the list, the key of its query and its cases, as cubin_run_list_read found them.
// Each record is EMBED_NULL where the run holds none
static void cubin_run_list_inputs(unsigned int line, const QryRecord **code, unsigned long long *query_key,
                                  const QryRecord **cases);
// the line `line` of a list parsed into `parsed`: 1, or 0 where it is not a line of a question
static int cubin_run_list_line(const char *line, CubinRunListLine *parsed);
static void cubin_run_verdict_row(unsigned long long query_key, unsigned int verdict, unsigned long long at, int dry);
static void cubin_run_launch_row(unsigned long long query_key, unsigned int outcome, unsigned int launches,
                                 unsigned long long nanoseconds, unsigned long long least, unsigned long long max,
                                 const char *message);
static int cubin_run_lines_open(CubinRunLines *lines, const char *name);
static int cubin_run_line(CubinRunLines *lines, char *line, embed_word room);
static void cubin_run_lines_close(CubinRunLines *lines);
static int cubin_run_cases_read(const QryRecord *cases);
static int cubin_run_member_written(VerbaLinea *line, const char *name, unsigned int priority, int carried);
static int cubin_run_telemetry_open(void);
static void cubin_run_telemetry_drain(void);
static int cubin_run_telemetry_faulted(CubinRunStatus status);
// The driver opened once a process: the facts of the part, the job on the tessera daemon, then the fault telemetry. The
// return is 1 where the driver is open. It is 0 where the driver or the daemon refused, and a note gives the cause. A
// carrier that is not on standby then passes QRY_CARRIER_OPENED
static int cubin_run_driver_opened(int standby);

static CubinRunStatus cubin_run_launch(const char *kernel, const CubinRunShape *shape, unsigned int launches,
                                       unsigned long long *nanoseconds);
static void cubin_run_code_out(const char *answers_path, const unsigned char *code, unsigned long long size);
static void cubin_run_dry_written(unsigned long long code_size, unsigned int registers, unsigned int launches,
                                  const CubinRunShape *shape, unsigned int verdict, unsigned long long at);
static void cubin_run_refusal_written(VerbaLinea *answers, int panicked, const char *code_path,
                                      unsigned long long code_size, unsigned int registers, unsigned int place,
                                      unsigned int launches, const CubinRunShape *shape, const char *status_name,
                                      CubinRunStatus status, unsigned int verdict, unsigned long long at);
static int cubin_run_question(const char *kernel, unsigned long long pattern_size, const char *code_path,
                              const QryRecord *code, unsigned long long query_key, unsigned int registers,
                              const QryRecord *cases, const char *answers_path, unsigned int place,
                              unsigned int launches, CubinRunShape shape, int shaped);
static int cubin_run_verdict_load(const char *name);

// The path of the faulted table of the part, which `--faulted` names. The table holds the probe instructions of
// launches that faulted the part, each a line `<low> <high> <cause>`. The cause is what the listener received, or `-`.
// The gate blocks each from the part from then on (cubin_safe_verdict_added). The table is a file of the tree, and
// each fault goes in as an addition to it. The path is empty where the words name none
static char s_faulted_path[CUBIN_RUN_INPUT_NAME];

static SassMachine s_machine;

static unsigned char s_pattern[CUBIN_RUN_BYTES];

static unsigned char s_code[CUBIN_RUN_BYTES];

static unsigned char s_container[CUBIN_RUN_BYTES];

static unsigned int s_exits[CUBIN_RUN_EXITS];

static unsigned int s_cases[CUBIN_RUN_THREADS_MAX][CUBIN_RUN_IN_WORDS];

static unsigned int s_case_count;

static unsigned int s_answers[CUBIN_RUN_THREADS_MAX][CUBIN_RUN_OUT_WORDS];

// The buffer of the run (qry_member.h). Every channel input that the carrier gets by name is a blob of it, the latest
// of that name. The carrier passes every answer, dry line and container that it gives to it. Only the writer of the
// run writes a file of the channel. The carrier carries nothing where it is EMBED_NULL (main)
static QryShared *s_run = EMBED_NULL;

// What the carrier reports, gathered in a line of its own and given whole after the call writes it
// (cubin_run_member_written). The answer of a question, its dry record and its call each have one
static VerbaLinea s_answers_line;

static VerbaLinea s_dry_line;

static VerbaLinea s_call_line;

static int s_telemetry_ready = 0;

static int s_events_ready = 0;

static unsigned long long s_xid_data[CUBIN_RUN_XID_MAX];

static char s_xid_text[CUBIN_RUN_XID_MAX][CUBIN_RUN_XID_TEXT];

static unsigned int s_xid_count = 0u;

// 1 where the last launch broke rule 7 of cubin_safe. The process launches nothing after it, and leaves the memory that
// the launch holds where it is. A launch that the part did not give back can still use it
static int s_launch_timed_out = 0;

// 1 where the last launch broke rule 8 of cubin_safe. The call reads it from the fault telemetry of the part, or the
// own word of the driver on the stop event. Then the part faulted, its context is corrupt, and the program answers the
// launch as refused
static int s_launch_faulted = 0;

// The least and the max block latency of the last timed question, the runs P6 reads (cubin_run_timed)
static unsigned long long s_timed_least;

static unsigned long long s_timed_max;

// the register count that the part reports for the last kernel that a launch loaded
// (platform_device_kernel_facts_read), or CUBIN_RUN_REGISTERS_UNREAD before the call reads it. The program reads the
// count from the part, and no question walks up to the boundary to find it
static unsigned int s_part_registers = CUBIN_RUN_REGISTERS_UNREAD;

// 1 once a question first passed the gate and the fault telemetry opened beside the platform
static int s_driver_opened = 0;

// 1 where the run is dry. The program writes every question and checks it against the gate as always, and none
// reaches the driver
static int s_dry = 0;

// against the vendor's own disassembler, which scaffolding compiles the same C through
static unsigned int s_facets = 0u;

static CubinRunClocks s_clocks;

// The pool of the program. It holds the vendor's tables for the gate on the persistent tier, about 20 MB for sm_86. It
// also holds the cells of a round. The default pool of 64 MiB does not hold them together
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 27u;
}

// The stack of each device thread of the carrier. The system keeps it for every thread that the part holds at once.
// The code of a question has no calls, and the widest frame of the platform, that of cellul.find, takes 1344 bytes on
// sm_86. Thus 2 KiB keeps the carrier near 140 MiB of stack on sm_86, and carriers on standby fit beside it
unsigned long long device_stack_bytes(void)
{
    return 2048ULL;
}

// the names of the gated list and of the lessons, empty where the words name none
static char s_gated_name[CUBIN_RUN_INPUT_NAME];
static char s_lessons_name[CUBIN_RUN_INPUT_NAME];

// the serial of a carrier on standby (--standby), empty where the process is not on standby. The place in the run that
// its wait starts from
static char s_standby_serial[CUBIN_RUN_INPUT_NAME];
static unsigned long long s_standby_place;

// the bounds of the line that reports where the time of a round went
#define CUBIN_RUN_CLOCKS_LINE 320u

// the lessons `name`, the blob of them in the run, loaded into the gate. A run with no such blob admits none. The
// return is 1, or 0 where the blob did not read
static int cubin_run_lessons_load(const char *name)
{
    const unsigned char *lessons = EMBED_NULL;
    unsigned long long lessons_size = 0ULL;
    return !qry_member_blob(name, &lessons, &lessons_size, EMBED_NULL) ||
           cubin_safe_admitted_read((const char *)lessons, lessons_size);
}

// `name` kept in `kept`, which has room for CUBIN_RUN_INPUT_NAME. The return is 1, or 0 with the reason printed where
// it does not fit
static int cubin_run_name_kept(char *kept, const char *name)
{
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    if (length >= CUBIN_RUN_INPUT_NAME)
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "the name ");
        mmgr_line_put(&engine_note.line, name);
        mmgr_line_put(&engine_note.line, " is longer than a name that the carrier keeps");
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = kept, .src = name, .bytes = length + 1u);
    return 1;
}

// the gated list and the lessons that the words named, loaded again from their latest blobs in the run. The return is
// 1, or 0 with the reason printed where one did not read
static int cubin_run_inputs_loaded(void)
{
    const int gated = (s_gated_name[0] == '\0') || cubin_run_verdict_load(s_gated_name);
    const int lessons = (s_lessons_name[0] == '\0') || cubin_run_lessons_load(s_lessons_name);
    if (!gated || !lessons)
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, gated ? "the lessons " : "the gated list ");
        mmgr_line_put(&engine_note.line, gated ? s_lessons_name : s_gated_name);
        mmgr_line_put(&engine_note.line, " did not read");
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
    }
    return gated && lessons;
}

// The questions of the list `list_name`, carried in this process, and their count added to `*questions`. Each line of
// the list is one question of no shape of its own. The line is `<code> <registers> <cases> <answers> <probe>
// [<launches>]`. The carrier times it over its launches where it gives a count that is not 0. It answers each to its
// own blob as it carries it. Each timed question's time is its own.
//
// A launch that the driver or the part refuses leaves a context that answers no other question. The questions after it
// stay unanswered. The channel carries them in a process of their own.
//
// One walk of the run finds the code and the cases of every line before the first question goes. The return is what
// the last question carried returned, or 2 with the reason printed where the list did not read
static int cubin_run_list_carried(const char *kernel, unsigned long long pattern_size, const char *list_name,
                                  unsigned int *questions)
{
    const CubinRunShape unshaped = {CUBIN_RUN_THREADS, 1u, 0u};
    const unsigned long long list_began = cubin_run_host_now();
    const int list_read = cubin_run_list_read(list_name);
    s_clocks.input += cubin_run_host_now() - list_began;
    CubinRunLines list;
    if (!list_read || !cubin_run_lines_open(&list, list_name))
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "the list did not read");
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
        return 2;
    }
    char line[4u * CUBIN_RUN_LINE];
    int carried = 0;
    unsigned int line_at = 0u;
    // a launch that faulted the part or hung ends the round: nothing launches after it in this process. No one answers
    // the questions left, and the teacher puts them again once the conference rules
    while ((carried == 0) && !s_launch_timed_out && cubin_run_line(&list, line, EMBED_SIZEOF(line)))
    {
        static CubinRunListLine s_parsed;
        if (!cubin_run_list_line(line, &s_parsed))
        {
            continue;
        }
        const QryRecord *code = EMBED_NULL;
        const QryRecord *cases = EMBED_NULL;
        unsigned long long query_key = 0ULL;
        cubin_run_list_inputs(line_at, &code, &query_key, &cases);
        carried = cubin_run_question(kernel, pattern_size, s_parsed.code_path, code, query_key, s_parsed.registers,
                                     cases, s_parsed.answers_path, s_parsed.place, s_parsed.launches, unshaped, 0);
        line_at += 1u;
    }
    cubin_run_lines_close(&list);
    *questions += line_at;
    return carried;
}

// The account of where the time of the carrier went over the round, a stage a clock, summed over every question. The
// call writes it into `text`, which has room for CUBIN_RUN_CLOCKS_LINE, and into the output of the carrier. Then it
// sets the clocks to 0 for the next round. The return is the bytes of the line
static unsigned long long cubin_run_clocks_written(unsigned int questions, char *text)
{
    VerbaLinea clocks_line = mmgr_line_over(text, CUBIN_RUN_CLOCKS_LINE);
    mmgr_line_put(&clocks_line, "carrier: ");
    mmgr_line_decimal(&clocks_line, questions, 1u);
    mmgr_line_put(&clocks_line, " questions; input ");
    mmgr_line_fixed(&clocks_line, (double)((double)s_clocks.input / 1000000000.0), 3u, 0u, EMBED_FALSE);
    mmgr_line_put(&clocks_line, " s, gate ");
    mmgr_line_fixed(&clocks_line, (double)((double)s_clocks.gate / 1000000000.0), 3u, 0u, EMBED_FALSE);
    mmgr_line_put(&clocks_line, " s (word ");
    mmgr_line_fixed(&clocks_line, (double)((double)s_clocks.gate_word / 1000000000.0), 3u, 0u, EMBED_FALSE);
    mmgr_line_put(&clocks_line, " s, write ");
    mmgr_line_fixed(&clocks_line, (double)((double)s_clocks.gate_write / 1000000000.0), 3u, 0u, EMBED_FALSE);
    mmgr_line_put(&clocks_line, " s, rules ");
    mmgr_line_fixed(&clocks_line, (double)((double)s_clocks.gate_rules / 1000000000.0), 3u, 0u, EMBED_FALSE);
    mmgr_line_put(&clocks_line, " s), load ");
    mmgr_line_fixed(&clocks_line, (double)((double)s_clocks.load / 1000000000.0), 3u, 0u, EMBED_FALSE);
    mmgr_line_put(&clocks_line, " s, memory ");
    mmgr_line_fixed(&clocks_line, (double)((double)s_clocks.memory / 1000000000.0), 3u, 0u, EMBED_FALSE);
    mmgr_line_put(&clocks_line, " s, launch ");
    mmgr_line_fixed(&clocks_line, (double)((double)s_clocks.launch / 1000000000.0), 3u, 0u, EMBED_FALSE);
    mmgr_line_put(&clocks_line, " s, telemetry ");
    mmgr_line_fixed(&clocks_line, (double)((double)s_clocks.telemetry / 1000000000.0), 3u, 0u, EMBED_FALSE);
    mmgr_line_put(&clocks_line, " s, passed ");
    mmgr_line_fixed(&clocks_line, (double)((double)s_clocks.passed / 1000000000.0), 3u, 0u, EMBED_FALSE);
    mmgr_line_put(&clocks_line, " s");
    mmgr_line_ch(&clocks_line, '\n');
    const unsigned long long length = mmgr_line_finish(&clocks_line);
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, text);
    platform_line_out_ended();
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_clocks, .bytes = EMBED_SIZEOF(s_clocks), .val = 0);
    return length;
}

// 1 where the name of `record` is `name`
static int cubin_run_record_named(const QryRecord *record, const char *name)
{
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    return (record->name_length == length) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = QRY_RECORD_NAME(record), .other = name, .bytes = length) == 0);
}

// The wait of a carrier that follows (--follow) for its next round. The call reads the run from the place `at` on. A
// record named `list_name` is the next round, and the return is 1. The record QRY_ROUND_END, or a writer that stops,
// ends the carrier, and the return is 0
static int cubin_run_round_followed(const char *list_name, unsigned long long at)
{
    for (;;)
    {
        const QryRecord *record = EMBED_NULL;
        while (qry_member_read(&at, &record))
        {
            if (cubin_run_record_named(record, list_name))
            {
                return 1;
            }
            if (cubin_run_record_named(record, QRY_ROUND_END))
            {
                return 0;
            }
        }
        if (!qry_member_viewed_writing(s_run))
        {
            return 0;
        }
        platform_paused(1u);
    }
}

// The wait of a carrier on standby for its call. The call reads the run from s_standby_place on. The record
// QRY_STANDBY_CALLED with the text s_standby_serial calls it, and the return is 1. The record QRY_STANDBY_END, or a
// writer that stops, ends it, and the return is 0
static int cubin_run_standby_called(void)
{
    const embed_word length =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = s_standby_serial, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    unsigned long long at = s_standby_place;
    for (;;)
    {
        const QryRecord *record = EMBED_NULL;
        while (qry_member_read(&at, &record))
        {
            if (cubin_run_record_named(record, QRY_STANDBY_CALLED) && (record->blob_length == length) &&
                (EMBED_CALL(memor.cmp, MemoriaCfg, .src = QRY_RECORD_BLOB(record), .other = s_standby_serial,
                            .bytes = length) == 0))
            {
                return 1;
            }
            if (cubin_run_record_named(record, QRY_STANDBY_END))
            {
                return 0;
            }
        }
        if (!qry_member_viewed_writing(s_run))
        {
            return 0;
        }
        platform_paused(1u);
    }
}

// A carrier on standby: the driver opened at the start, then the wait for the call. A fault of another process can
// lose the context of the part. Thus the call waits on the device once after the call, before the first round. It
// then loads the gated list and the lessons again. The return is 1 where the carrier can carry the round
static int cubin_run_standby_ready(void)
{
    if (!cubin_run_driver_opened(1) || !cubin_run_standby_called())
    {
        return 0;
    }
    if (!platform_device_waited())
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "the carrier on standby lost its context before its call");
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
        return 0;
    }
    return cubin_run_inputs_loaded();
}

int program_main(int count, char **words)
{
    // the run: every input after comes from it, and every answer goes to it. A live run's record of what the part got
    // and of any fault that it gives back is critical, and no setting turns it off. With no writer it has nowhere to
    // go, and the carrier carries nothing
    s_run = qry_member_run();
    if (s_run == EMBED_NULL)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "orior_cubin_run: no query writer runs: ");
            mmgr_line_put(&engine_note.line, QRY_ENVIRONMENT);
            mmgr_line_put(&engine_note.line, " names no .qry a writer has open");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 2;
    }
    // `--dry` before the machine file runs every question as ever up to the driver, and none past it
    if ((count >= 2) && (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = words[1], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                    .other = "--dry", .ci = EMBED_FALSE)))
    {
        s_dry = 1;
        words[1] = words[0];
        words += 1;
        count -= 1;
    }
    // the facets come after --dry, each to pop out one object of the carry for a read off the part. The flag --full
    // pops them all. A dry run with no facet pops out the diff from its first question, as ever. The flag --gated
    // <file> takes the feedback of the vendor, the encodings that its disassembler blocked. On a live run, the carrier
    // blocks a probe instruction that matches one before it reaches the part
    while ((count >= 2) &&
           (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = words[1], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = "--", .ci = EMBED_FALSE)) &&
           (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = words[1], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = "--list", .ci = EMBED_FALSE)))
    {
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = words[1], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = "--gated", .ci = EMBED_FALSE))
        {
            if ((count < 3) || !cubin_run_name_kept(s_gated_name, words[2]) || !cubin_run_verdict_load(words[2]))
            {
                {
                    EngineNote engine_note;
                    engine_note_begun(&engine_note);
                    mmgr_line_put(&engine_note.line, "the gated list ");
                    mmgr_line_put(&engine_note.line, (count < 3) ? "(none)" : words[2]);
                    mmgr_line_put(&engine_note.line, " did not read");
                    mmgr_line_ch(&engine_note.line, '\n');
                    engine_note_written(&engine_note);
                }
                return 2;
            }
            words[2] = words[0];
            words += 2;
            count -= 2;
            continue;
        }
        // --standby <serial> <place> puts a live carrier that follows its list on standby (QRY_STANDBY_CALLED)
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = words[1], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = "--standby", .ci = EMBED_FALSE))
        {
            if ((count < 4) || !cubin_run_name_kept(s_standby_serial, words[2]))
            {
                {
                    EngineNote engine_note;
                    engine_note_begun(&engine_note);
                    mmgr_line_put(&engine_note.line, "--standby names no serial and place");
                    mmgr_line_ch(&engine_note.line, '\n');
                    engine_note_written(&engine_note);
                }
                return 2;
            }
            s_standby_place =
                EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = words[3], .end = EMBED_NULL, .base = 10);
            words[3] = words[0];
            words += 3;
            count -= 3;
            continue;
        }
        // --faulted <path> names the faulted table of the part, a file of the tree. It comes before --gated, which
        // loads the table with the gated list. A live run needs it, and each fault goes in as an addition to it
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = words[1], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = "--faulted", .ci = EMBED_FALSE))
        {
            if ((count < 3) || !cubin_run_name_kept(s_faulted_path, words[2]))
            {
                {
                    EngineNote engine_note;
                    engine_note_begun(&engine_note);
                    mmgr_line_put(&engine_note.line, "--faulted names no table that the carrier keeps");
                    mmgr_line_ch(&engine_note.line, '\n');
                    engine_note_written(&engine_note);
                }
                return 2;
            }
            words[2] = words[0];
            words += 2;
            count -= 2;
            continue;
        }
        // --lessons <file> takes the lessons that a conference taught, the blob of them in the run. Every encoding that
        // a lesson admits goes past rule 3 (cubin_safe_admitted_read). A run with no such blob admits none
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = words[1], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = "--lessons", .ci = EMBED_FALSE))
        {
            if (count < 3)
            {
                {
                    EngineNote engine_note;
                    engine_note_begun(&engine_note);
                    mmgr_line_put(&engine_note.line, "--lessons names no file");
                    mmgr_line_ch(&engine_note.line, '\n');
                    engine_note_written(&engine_note);
                }
                return 2;
            }
            if (!cubin_run_name_kept(s_lessons_name, words[2]))
            {
                return 2;
            }
            if (!cubin_run_lessons_load(words[2]))
            {
                {
                    EngineNote engine_note;
                    engine_note_begun(&engine_note);
                    mmgr_line_put(&engine_note.line, "the lessons ");
                    mmgr_line_put(&engine_note.line, words[2]);
                    mmgr_line_put(&engine_note.line, " did not read");
                    mmgr_line_ch(&engine_note.line, '\n');
                    engine_note_written(&engine_note);
                }
                return 2;
            }
            words[2] = words[0];
            words += 2;
            count -= 2;
            continue;
        }
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = words[1], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = "--full", .ci = EMBED_FALSE))
        {
            s_facets = CUBIN_FACET_QUERY | CUBIN_FACET_GATE | CUBIN_FACET_VENDOR;
        }
        else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = words[1], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "--query", .ci = EMBED_FALSE))
        {
            s_facets |= CUBIN_FACET_QUERY;
        }
        else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = words[1], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "--gate-check", .ci = EMBED_FALSE))
        {
            s_facets |= CUBIN_FACET_GATE;
        }
        else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = words[1], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "--diff-output-against-vendor", .ci = EMBED_FALSE))
        {
            s_facets |= CUBIN_FACET_VENDOR;
        }
        else
        {
            break;
        }
        words[1] = words[0];
        words += 1;
        count -= 1;
    }
    const int followed =
        (count == 5) && (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = words[3], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                    .other = "--follow", .ci = EMBED_FALSE));
    const int listed =
        followed ||
        ((count == 5) && (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = words[3], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                     .other = "--list", .ci = EMBED_FALSE)));
    if (!listed && (count != 8) && (count != 9) && (count != 11) && (count != 12))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(
                &engine_note.line,
                "orior_cubin_run <machine file> <layout> <code> <registers> <cases> <answers> <probe> [<launches> "
                "[<threads> <blocks> [<shared bytes>]]]\norior_cubin_run <machine file> <layout> --list|--follow "
                "<list>\n"
                "orior_cubin_run [--dry [--full|--query|--gate-check|--diff-output-against-vendor]...] [--faulted "
                "<path>] [--gated <file>] [--lessons <file>] [--standby <serial> <place>] <machine file> ...");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 2;
    }
    // a carrier on standby is live, and follows its list
    if ((s_standby_serial[0] != '\0') && (s_dry || !followed))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "--standby needs a live carrier with --follow");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 2;
    }
    // a live run blocks each encoding that faulted the part before, and keeps each new fault in the table
    if (!s_dry && (s_faulted_path[0] == '\0'))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "a live run needs the faulted table of the part (--faulted <path>)");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 2;
    }
    char kernel[256];
    const unsigned long long pattern_size =
        cubin_pattern_read(words[2], s_pattern, EMBED_SIZEOF(s_pattern), kernel, EMBED_SIZEOF(kernel));
    if (!sass_machine_read(&s_machine, words[1]))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "the machine file did not read");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 2;
    }
    // the gate reads every instruction of every question against the forms, and finds the places of the forms once
    sass_encoding_places_built(&s_machine);
    // the vendor's instruction set for the part, where the tables step pulled it. It gives rules 13 and 14 of the gate,
    // and the longest stall of a probe that the safety word and rule 2 read. Without it, those two rules block
    // nothing. Thus a live run needs it
    if (!cubin_safe_tables_read(s_machine.part) && !s_dry)
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "a live run needs the instruction set of the part (imp protocol tables ");
        mmgr_line_put(&engine_note.line, s_machine.part);
        mmgr_line_put(&engine_note.line, " --leave all)");
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
        return 2;
    }
    // the clock the part named beside the machine file, where it names one and the listener answers. A dry run takes
    // the part out, and opens nothing of it
    if (!s_dry)
    {
        cubin_run_clock_open(words[1]);
    }
    const CubinRunShape unshaped = {CUBIN_RUN_THREADS, 1u, 0u};
    if (!listed)
    {
        const unsigned int place = (unsigned int)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = words[7],
                                                            .end = EMBED_NULL, .base = 10);
        const unsigned int launches = (count >= 9)
                                          ? (unsigned int)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg,
                                                                     .src = words[8], .end = EMBED_NULL, .base = 10)
                                          : 0u;
        // a shape is its threads and its blocks, and the bytes of its shared region where a twelfth word names them
        const int shaped = (count >= 11);
        const CubinRunShape shape = {shaped ? (unsigned int)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg,
                                                                       .src = words[9], .end = EMBED_NULL, .base = 10)
                                            : CUBIN_RUN_THREADS,
                                     shaped ? (unsigned int)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg,
                                                                       .src = words[10], .end = EMBED_NULL, .base = 10)
                                            : 1u,
                                     (count == 12)
                                         ? (unsigned int)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg,
                                                                    .src = words[11], .end = EMBED_NULL, .base = 10)
                                         : 0u};
        unsigned long long query_key = 0ULL;
        unsigned long long cases_place = 0ULL;
        const QryRecord *const code = cubin_run_latest(words[3], &query_key);
        const QryRecord *const cases = cubin_run_latest(words[5], &cases_place);
        const int carried = cubin_run_question(kernel, pattern_size, words[3], code, query_key,
                                               (unsigned int)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg,
                                                                        .src = words[4], .end = EMBED_NULL, .base = 10),
                                               cases, words[6], place, launches, shaped ? shape : unshaped, shaped);
        cubin_run_job_released();
        return (carried == 2) ? 2 : 0;
    }
    // The list carried in this process. With --follow, the carrier then passes QRY_ROUND_CARRIED, and waits in the
    // run for the next record of the list. That is the next round, and the carrier carries it in this same process,
    // with the gated list and the lessons loaded again. A round that faulted the part or hung ends the process, as
    // with --list.
    //
    // A carrier on standby opens the driver first, and waits for its call before the first round
    if ((s_standby_serial[0] != '\0') && !cubin_run_standby_ready())
    {
        cubin_run_job_released();
        return QRY_STANDBY_UNCARRIED;
    }
    char clocks_text[CUBIN_RUN_CLOCKS_LINE];
    int carried = 0;
    int next = 1;
    while (next)
    {
        unsigned long long list_place = 0ULL;
        (void)cubin_run_latest(words[4], &list_place);
        unsigned int questions = 0u;
        carried = cubin_run_list_carried(kernel, pattern_size, words[4], &questions);
        const unsigned long long clocks_length = cubin_run_clocks_written(questions, clocks_text);
        next = followed && (carried == 0) && !s_launch_timed_out;
        if (next)
        {
            (void)qry_member_append(QRY_ROUND_CARRIED, clocks_text, clocks_length, QRY_ORDINARY);
            next = cubin_run_round_followed(words[4], list_place + 1ULL) && cubin_run_inputs_loaded();
            carried = next ? 0 : carried;
        }
    }
    cubin_run_job_released();
    return (carried == 2) ? 2 : 0;
}

// The input. It holds a blob or a file read, the query key, and the verdict and launch rows put to the run.
// Also the input's lines and the cases of a launch. Last, what the carrier reports of an answer, a dry run or a call.

// the channel input `name` read whole into `bytes`, which has room for `room`: the latest blob of it in the run. The
// return is the bytes read, or 0 where the read failed or it does not fit
static unsigned long long cubin_run_input(const char *name, unsigned char *bytes, unsigned long long room)
{
    const unsigned char *blob = EMBED_NULL;
    unsigned long long size = 0ULL;
    if (!qry_member_blob(name, &blob, &size, EMBED_NULL) || (size >= room))
    {
        return 0ULL;
    }
    // the blob fits `bytes`, whose count an embed_word represents
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = bytes, .src = blob, .bytes = (embed_word)size);
    return size;
}

// the code of a question, the blob of the record `code`, copied into s_code. The return is its bytes, or 0 where there
// is no record or the blob does not fit
static unsigned long long cubin_run_code_read(const QryRecord *code)
{
    if ((code == EMBED_NULL) || (code->blob_length >= EMBED_SIZEOF(s_code)))
    {
        return 0ULL;
    }
    // the blob fits s_code, whose count an embed_word represents
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_code, .src = QRY_RECORD_BLOB(code),
               .bytes = (embed_word)code->blob_length);
    return code->blob_length;
}

// The latest record of `name` in the run, the code or the cases of a question carried alone. Its place goes into
// `place`. The place of a code is the key of its query. The return is EMBED_NULL where the run holds none
static const QryRecord *cubin_run_latest(const char *name, unsigned long long *place)
{
    const QryRecord *record = EMBED_NULL;
    *place = 0ULL;
    return qry_member_latest(name, &record, place) ? record : EMBED_NULL;
}

// The names of the code and the cases of each line of the list, at max CUBIN_RUN_LIST_MAX lines. Then the room of
// their sort, and the record and the place that each gets. The code of line n is at 2n, and its cases at 2n + 1
static QryNamed s_list_named[2u * CUBIN_RUN_LIST_MAX];
static QryNamed s_list_scratch[2u * CUBIN_RUN_LIST_MAX];
static const QryRecord *s_list_records[2u * CUBIN_RUN_LIST_MAX];
static unsigned long long s_list_places[2u * CUBIN_RUN_LIST_MAX];
static unsigned int s_list_lines = 0u;

// `name` put as the entry `at` of the names of the list: 1, or 0 where it is longer than a name that the run finds
static int cubin_run_list_named(unsigned int at, const char *name)
{
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    if (length > QRY_NAMED_MAX_LEN)
    {
        return 0;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_list_named[at], .bytes = EMBED_SIZEOF(s_list_named[at]), .val = 0);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_list_named[at].name, .src = name, .bytes = length);
    s_list_named[at].at = at;
    return 1;
}

static int cubin_run_list_read(const char *name)
{
    CubinRunLines list;
    s_list_lines = 0u;
    if (!cubin_run_lines_open(&list, name))
    {
        return 0;
    }
    char line[4u * CUBIN_RUN_LINE];
    int read = 1;
    while (read && cubin_run_line(&list, line, EMBED_SIZEOF(line)))
    {
        CubinRunListLine parsed;
        if (!cubin_run_list_line(line, &parsed))
        {
            continue;
        }
        read = (s_list_lines < CUBIN_RUN_LIST_MAX) && cubin_run_list_named(2u * s_list_lines, parsed.code_path) &&
               cubin_run_list_named((2u * s_list_lines) + 1u, parsed.cases_path);
        s_list_lines += read ? 1u : 0u;
    }
    cubin_run_lines_close(&list);
    if (read)
    {
        (void)qry_member_latest_named(s_list_named, s_list_scratch, 2u * s_list_lines, 0ULL, s_list_records,
                                      s_list_places);
    }
    return read;
}

static void cubin_run_list_inputs(unsigned int line, const QryRecord **code, unsigned long long *query_key,
                                  const QryRecord **cases)
{
    const int listed = (line < s_list_lines);
    *code = listed ? s_list_records[2u * line] : EMBED_NULL;
    *query_key = listed ? s_list_places[2u * line] : 0ULL;
    *cases = listed ? s_list_records[(2u * line) + 1u] : EMBED_NULL;
}

static int cubin_run_list_line(const char *line, CubinRunListLine *parsed)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = parsed, .bytes = EMBED_SIZEOF(*parsed), .val = 0);
    const char *at = line;
    if (!line_word(&at, parsed->code_path, EMBED_SIZEOF(parsed->code_path)) ||
        !line_unsigned(&at, &parsed->registers) ||
        !line_word(&at, parsed->cases_path, EMBED_SIZEOF(parsed->cases_path)) ||
        !line_word(&at, parsed->answers_path, EMBED_SIZEOF(parsed->answers_path)) ||
        !line_unsigned(&at, &parsed->place))
    {
        return 0;
    }
    // the launches follow where the list names them
    line_unsigned(&at, &parsed->launches);
    return 1;
}

// the verdict of the gate on the query `query_key`, `verdict`, and the byte `at` that it blocked at. It is a row of the
// table of verdicts of the run: put or blocked, and carried where the part is there to carry it
static void cubin_run_verdict_row(unsigned long long query_key, unsigned int verdict, unsigned long long at, int dry)
{
    const char *const reason = cubin_safe_name(verdict);
    const int gated = (verdict != CUBIN_SAFE);
    unsigned long long row[2u + 6] = {
        0ULL,
        0ULL,
        query_key,
        verdict,
        gated ? 1ULL : 0ULL,
        gated ? at : 0ULL,
        table_text(reason, EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = reason, .cap = PLATFORM_TEXT_TO_TERMINATOR)),
        dry ? 0ULL : 1ULL};
    who_words(WHO_HERE, row);
    qry_member_append(CUBIN_RUN_VERDICTS, row, EMBED_SIZEOF(row), QRY_ORDINARY);
}

// a launch of the query `query_key`, its outcome `outcome`, and what the carrier reported of it, `message`, empty where
// it answered. It is a row of the table of launches of the run, with the count and times of its timed launches
static void cubin_run_launch_row(unsigned long long query_key, unsigned int outcome, unsigned int launches,
                                 unsigned long long nanoseconds, unsigned long long least, unsigned long long max,
                                 const char *message)
{
    unsigned long long row[2u + 7] = {0ULL,
                                      0ULL,
                                      query_key,
                                      outcome,
                                      launches,
                                      nanoseconds,
                                      least,
                                      max,
                                      table_text(message, EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = message,
                                                                     .cap = PLATFORM_TEXT_TO_TERMINATOR))};
    who_words(WHO_HERE, row);
    qry_member_append(CUBIN_RUN_LAUNCHES, row, EMBED_SIZEOF(row), QRY_ORDINARY);
}

// the lines of the input `name` opened: 1, or 0 where it is not there
static int cubin_run_lines_open(CubinRunLines *lines, const char *name)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = lines, .bytes = EMBED_SIZEOF(*lines), .val = 0);
    return qry_member_blob(name, &lines->bytes, &lines->size, EMBED_NULL);
}

// the next line into `line`, which has room for `room`, as much of it as fits and its end retained: 1, or 0 past the
// last
static int cubin_run_line(CubinRunLines *lines, char *line, embed_word room)
{
    if (lines->at >= lines->size)
    {
        return 0;
    }
    const unsigned char *const start = lines->bytes + lines->at;
    const unsigned char *const end = (const unsigned char *)EMBED_CALL(
        memor.chr, MemoriaCfg, .src = start, .bytes = (embed_word)(lines->size - lines->at), .val = '\n');
    const embed_word length =
        (end != EMBED_NULL) ? ((embed_word)(end - start) + 1u) : (embed_word)(lines->size - lines->at);
    const embed_word copied = (length < (room - 1u)) ? length : (room - 1u);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = line, .src = start, .bytes = copied);
    line[copied] = '\0';
    lines->at += length;
    return 1;
}

static void cubin_run_lines_close(CubinRunLines *lines)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = lines, .bytes = EMBED_SIZEOF(*lines), .val = 0);
}

// the cases of a question, the blob of the record `cases`, read into s_cases. The return is 1, or 0 where there is no
// record, or it contains no case or more than a launch's threads
static int cubin_run_cases_read(const QryRecord *cases)
{
    if (cases == EMBED_NULL)
    {
        return 0;
    }
    CubinRunLines lines = {QRY_RECORD_BLOB(cases), cases->blob_length, 0ULL};
    char line[CUBIN_RUN_LINE];
    unsigned int count = 0u;
    int fits = 1;
    while (fits && cubin_run_line(&lines, line, EMBED_SIZEOF(line)))
    {
        unsigned int words[CUBIN_RUN_IN_WORDS] = {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u};
        const char *at = line;
        unsigned int read = 0u;
        unsigned long long word = 0ULL;
        while ((read < CUBIN_RUN_IN_WORDS) && line_number(&at, 1, &word) && (word <= 0xffffffffULL))
        {
            // the test above bounds the word inside 32 bits
            words[read] = (unsigned int)word;
            read += 1u;
        }
        if (read == 0u)
        {
            continue;
        }
        fits = (count < CUBIN_RUN_THREADS_MAX);
        if (fits)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_cases[count], .src = words, .bytes = EMBED_SIZEOF(words));
            count += 1u;
        }
    }
    cubin_run_lines_close(&lines);
    s_case_count = count;
    return fits && (count != 0u);
}

// the rooms that the answer of the carrier, its dry record and its call gather in, each at max what a record holds
static char s_answer_bytes[QRY_WRITER_RING_BYTES / 2ULL];
static char s_dry_bytes[QRY_WRITER_RING_BYTES / 2ULL];
static char s_call_bytes[QRY_WRITER_RING_BYTES / 2ULL];
static VerbaLinea s_answers_line = {.out = s_answer_bytes, .capacity = EMBED_SIZEOF(s_answer_bytes)};
static VerbaLinea s_dry_line = {.out = s_dry_bytes, .capacity = EMBED_SIZEOF(s_dry_bytes)};
static VerbaLinea s_call_line = {.out = s_call_bytes, .capacity = EMBED_SIZEOF(s_call_bytes)};

// What `line` holds, given whole as `name`: passed to the run at `priority`, a blob of its own after any of the name
// before it. The return is `carried` where the call gave it, and 2 where it did not. Either way, the call lets go what
// it wrote
static int cubin_run_member_written(VerbaLinea *line, const char *name, unsigned int priority, int carried)
{
    const int given = mmgr_line_ok(line) && (qry_member_append(name, line->out, line->at, priority) != 0);
    line->at = 0ULL;
    return given ? carried : 2;
}

// The question. It holds the safety word positioned on the code, and a refusal's cause received and
// reported. Also the fault recorded, the account given, one question carried, and the verdict loaded.

// a part of a driver's error name and the cause a conference reads it as (overseer.h)
typedef struct
{
    const char *part;
    const char *cause;
} CubinRunCauseName;

// the bits `first` to `last` of the instruction `low` and `high` make set to `value`
static void cubin_run_bits_set(unsigned long long *low, unsigned long long *high, unsigned int first, unsigned int last,
                               unsigned long long value)
{
    for (unsigned int bit = first; bit <= last; bit += 1u)
    {
        unsigned long long *const word = (bit < 64u) ? low : high;
        const unsigned long long one = (value >> (bit - first)) & 1ULL;
        *word = (*word & ~(1ULL << (bit % 64u))) | (one << (bit % 64u));
    }
}

// The safety word, applied to `code` before the part sees it (P9). Every instruction waits on all six barriers. The
// probe at `probe_place`, where the code holds one, stalls the longest that its class reads with its other bits
// (cubin_safe_stall_longest). The vendor's disassembler reads that word as the part reads it.
//
// The probe sets the barriers of the assembler's rule (sass_control_safe), read off the schedule of its operation. The
// vendor's tables name that operation (cubin_safe_mnemonic). A late operation sets write barrier 0. The next
// instruction then waits for its result. A store sets read barrier 1. The next writer of its operands then waits until
// the store reads them.
//
// Any other probe uses no barrier. A barrier that nothing releases stops the wait after it.
//
// The protocol sends the code as the part accepted it, and names the probe. The carrier sets the own word of the
// scheduler
static void cubin_run_safe_word(unsigned char *code, unsigned long long code_size, unsigned int probe_place)
{
    const unsigned int places = (unsigned int)(code_size / 16ULL);
    for (unsigned int place = 0u; place < places; place += 1u)
    {
        unsigned long long low =
            EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = code + place * 16u, .width = MMGR_ENDIAN_64);
        unsigned long long high =
            EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = code + (place * 16u) + 8u, .width = MMGR_ENDIAN_64);
        cubin_run_bits_set(&low, &high, SASS_WAIT_FIRST, SASS_WAIT_FIRST + 5u, SASS_WAIT_EVERY);
        if (place == probe_place)
        {
            const char *const operation = cubin_safe_mnemonic(low, high);
            unsigned int soonest = SASS_STALL_MAX_LEN;
            const unsigned int schedule = (operation != EMBED_NULL)
                                              ? sass_operation_schedule(&s_machine, operation, &soonest)
                                              : SASS_SCHEDULE_FIXED;
            cubin_run_bits_set(&low, &high, SASS_WRITE_BARRIER_FIRST, SASS_WRITE_BARRIER_FIRST + 2u,
                               (schedule == SASS_SCHEDULE_LATE) ? 0ULL : SASS_BARRIER_NONE);
            cubin_run_bits_set(&low, &high, SASS_READ_BARRIER_FIRST, SASS_READ_BARRIER_FIRST + 2u,
                               (schedule == SASS_SCHEDULE_STORE) ? 1ULL : SASS_BARRIER_NONE);
            cubin_run_bits_set(&low, &high, SASS_STALL_FIRST, SASS_STALL_FIRST + 3u,
                               cubin_safe_stall_longest(low, high));
        }
        (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = code + place * 16u, .val = low,
                         .width = MMGR_ENDIAN_64);
        (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = code + (place * 16u) + 8u, .val = high,
                         .width = MMGR_ENDIAN_64);
    }
}

// The errors of the driver, by the cause that each reads as. The cause is the own encoding of the instruction where
// the part did not take the code or run it. It is an address that the code reached, or a register past what the kernel
// allots. It is a launch that did not return, or an exception that names none of those
static const CubinRunCauseName s_cause_names[] = {{"ILLEGAL_INSTRUCTION", "instruction"},
                                                  {"INVALID_PC", "instruction"},
                                                  {"INVALID_IMAGE", "instruction"},
                                                  {"INVALID_SOURCE", "instruction"},
                                                  {"NO_BINARY_FOR_GPU", "instruction"},
                                                  {"INVALID_PTX", "instruction"},
                                                  {"ADDRESS", "address"},
                                                  {"OUT_OF_RESOURCES", "register"},
                                                  {"TIMEOUT", "time"},
                                                  {"LAUNCH_FAILED", "exception"},
                                                  {"HARDWARE_STACK_ERROR", "exception"},
                                                  {"ASSERT", "exception"}};

// the cause the driver's error `name` reads as, EMBED_NULL where it reads none
static const char *cubin_run_cause_named(const char *name)
{
    for (embed_word at = 0u;
         (name != EMBED_NULL) && (at < (EMBED_SIZEOF(s_cause_names) / EMBED_SIZEOF(s_cause_names[0]))); at += 1u)
    {
        if (EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = s_cause_names[at].part, .other_cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .ci = EMBED_FALSE) != EMBED_NULL)
        {
            return s_cause_names[at].cause;
        }
    }
    return EMBED_NULL;
}

// The cause that the Xid critical errors that the part stamped read as. First comes the own text of the driver for
// one, where the log of the system records it. A register out of range reads as a register, and an illegal
// instruction as the instruction. An address out of range, or a fault of the memory map, reads as an address.
//
// Then comes its number. A fault of the memory map of the part (31) reads as an address. A channel that stopped (8),
// or a context switch past its time (109), reads as a launch that did not return. An exception of the graphics engine
// (13) or of its class (69) reads as an exception. The return is the first of those, in that order, that the errors
// carry, or EMBED_NULL where they carry none
static const char *cubin_run_listener_cause(void)
{
    static const char *const s_driver_messages[] = {"Out Of Range Register", "Illegal Instruction",
                                                    "Out Of Range Address", "MMU Fault"};
    static const char *const s_driver_causes[] = {"register", "instruction", "address", "address"};
    for (embed_word message = 0u; message < (EMBED_SIZEOF(s_driver_messages) / EMBED_SIZEOF(s_driver_messages[0]));
         message += 1u)
    {
        for (unsigned int place = 0u; (place < s_xid_count) && (place < CUBIN_RUN_XID_MAX); place += 1u)
        {
            if (EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = s_xid_text[place], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                           .other = s_driver_messages[message], .other_cap = PLATFORM_TEXT_TO_TERMINATOR,
                           .ci = EMBED_FALSE) != EMBED_NULL)
            {
                return s_driver_causes[message];
            }
        }
    }
    static const unsigned long long s_listener_events[] = {31ULL, 8ULL, 109ULL, 13ULL, 69ULL};
    static const char *const s_listener_causes[] = {"address", "time", "time", "exception", "exception"};
    for (embed_word event = 0u; event < (EMBED_SIZEOF(s_listener_events) / EMBED_SIZEOF(s_listener_events[0]));
         event += 1u)
    {
        for (unsigned int place = 0u; (place < s_xid_count) && (place < CUBIN_RUN_XID_MAX); place += 1u)
        {
            if (s_xid_data[place] == s_listener_events[event])
            {
                return s_listener_causes[event];
            }
        }
    }
    return EMBED_NULL;
}

// The probe instruction `low` `high` of a launch that faulted the part goes into the faulted table as a line. The line
// also holds the cause that the BAR0 driver received. The call passes it as critical, so that it is on disk before the
// carrier goes on. It also blocks it from the part in this process at once
static void cubin_run_faulted_stored(unsigned long long low, unsigned long long high, const char *cause)
{
    // two words of 16 digits, two spaces, the longest cause and the newline
    char added_bytes[64];
    VerbaLinea added = mmgr_line_over(added_bytes, EMBED_SIZEOF(added_bytes));
    mmgr_line_hex(&added, low, 16u);
    mmgr_line_put(&added, " ");
    mmgr_line_hex(&added, high, 16u);
    mmgr_line_put(&added, " ");
    mmgr_line_put(&added, (cause != EMBED_NULL) ? cause : "-");
    mmgr_line_put(&added, "\n");
    if ((s_faulted_path[0] != '\0') && mmgr_line_ok(&added))
    {
        qry_member_added(s_faulted_path, added.out, added.at, QRY_CRITICAL);
    }
    char line[48];
    {
        VerbaLinea buffer_line = mmgr_line_over(line, EMBED_SIZEOF(line));
        mmgr_line_hex(&buffer_line, low, 16u);
        mmgr_line_put(&buffer_line, " ");
        mmgr_line_hex(&buffer_line, high, 16u);
        mmgr_line_put(&buffer_line, "\n");
        (void)mmgr_line_finish(&buffer_line);
    }
    cubin_safe_verdict_added(line,
                             EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR));
}

// The account `call` contains written in the answer `answers` too, and passed as a panic of the call where `panicked`
// and the run's writer runs. Let go either way
static void cubin_run_account_given(VerbaLinea *answers, VerbaLinea *call, int panicked)
{
    // an account is a line, far below what an int counts
    mmgr_line_put_n(answers, call->out, call->at);
    if (panicked)
    {
        cubin_run_member_written(call, QRY_PANIC_CALL, QRY_PANIC, 0);
    }
    call->at = 0u;
}

// A launch that the part refused. The call writes its accounts in its answer `answers` after the refusal, where the
// conference that the refusal calls reads them (overseer.h). The accounts are these:
//
// - the account of the proctor, the own account of the carrier, of the launch that it carried
// - the account of the BAR0 driver, the fault telemetry of the part, of the Xid critical errors that the part stamped
//   against it
// - the account of the gate, of the code that it passed, its verdict, the gated list and the probe instruction against
//   it
//
// The proctor and the BAR0 driver each end in the cause that they read, where they read one. The carrier can lose its
// mind: a launch faulted the part, or hung past its bound. Then the call also passes each account as a panic of the
// call (QRY_PANIC_CALL) to the run. That opens the line that every party of the run sees. Nothing waits on the disk,
// and the carrier goes on from the part at once
static void cubin_run_refusal_written(VerbaLinea *answers, int panicked, const char *code_path,
                                      unsigned long long code_size, unsigned int registers, unsigned int probe_place,
                                      unsigned int launches, const CubinRunShape *shape, const char *status_name,
                                      CubinRunStatus status, unsigned int verdict, unsigned long long at)
{
    VerbaLinea *const call = &s_call_line;
    call->at = 0u;
    const char *const proctor_cause = cubin_run_cause_named(status_name);
    mmgr_line_put(call, "proctor: the launch of ");
    mmgr_line_put(call, code_path);
    mmgr_line_put(call, ", ");
    mmgr_line_decimal(call, (unsigned long long)(code_size), 0u);
    mmgr_line_put(call, " bytes of code, ");
    mmgr_line_decimal(call, (unsigned long long)(registers), 0u);
    mmgr_line_put(call, " registers, ");
    mmgr_line_decimal(call, (unsigned long long)(shape->threads), 0u);
    mmgr_line_put(call, " threads in ");
    mmgr_line_decimal(call, (unsigned long long)(shape->blocks), 0u);
    mmgr_line_put(call, " blocks over ");
    mmgr_line_decimal(call, (unsigned long long)(s_case_count), 0u);
    mmgr_line_put(call, " cases, ");
    mmgr_line_decimal(call, (unsigned long long)(launches), 0u);
    mmgr_line_put(call, " launches timed after it, ");
    mmgr_line_put(call, s_launch_faulted     ? "faulted the part"
                        : s_launch_timed_out ? "hung past its bound"
                                             : "was refused, the part left whole");
    mmgr_line_put(call, ": the driver's status ");
    mmgr_line_put(call, (status_name != EMBED_NULL) ? status_name : "with no name");
    mmgr_line_put(call, " (");
    mmgr_line_decimal_signed(call, (long long)(status));
    mmgr_line_put(call, ")");
    mmgr_line_put(call, (proctor_cause != EMBED_NULL) ? "; cause " : "");
    mmgr_line_put(call, (proctor_cause != EMBED_NULL) ? proctor_cause : "");
    mmgr_line_put(call, "\n");
    cubin_run_account_given(answers, call, panicked);
    const char *const listener_cause = cubin_run_listener_cause();
    if (!s_telemetry_ready && !s_events_ready)
    {
        mmgr_line_put(call, "listener: the part's fault telemetry was not reached this run, and received nothing\n");
    }
    else if (s_xid_count == 0u)
    {
        mmgr_line_put(call, "listener: the part stamped no Xid critical error against the launch\n");
    }
    else
    {
        mmgr_line_put(call, "listener: the part stamped ");
        mmgr_line_decimal(call, (unsigned long long)(s_xid_count), 0u);
        mmgr_line_put(call, " Xid critical errors against the launch, Xid");
        for (unsigned int place = 0u; (place < s_xid_count) && (place < CUBIN_RUN_XID_MAX); place += 1u)
        {
            mmgr_line_put(call, " ");
            mmgr_line_decimal(call, (unsigned long long)(s_xid_data[place]), 0u);
            if (s_xid_text[place][0] != '\0')
            {
                mmgr_line_put(call, " (");
                mmgr_line_put(call, s_xid_text[place]);
                mmgr_line_put(call, ")");
            }
        }
        mmgr_line_put(call, (s_xid_count > CUBIN_RUN_XID_MAX) ? " ..." : "");
        mmgr_line_put(call, (listener_cause != EMBED_NULL) ? "; cause " : "");
        mmgr_line_put(call, (listener_cause != EMBED_NULL) ? listener_cause : "");
        mmgr_line_put(call, "\n");
    }
    cubin_run_account_given(answers, call, panicked);
    // the probe instruction as the gate read it, the safety word positioned on, where the code contains a probe
    const int placed = (((unsigned long long)probe_place * 16ULL) + 16ULL) <= code_size;
    const unsigned long long low =
        placed ? EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = s_code + probe_place * 16u, .width = MMGR_ENDIAN_64)
               : 0ULL;
    const unsigned long long high = placed
                                        ? EMBED_CALL(parva_extremitas.rd, EndianCfg,
                                                     .src = s_code + (probe_place * 16u) + 8u, .width = MMGR_ENDIAN_64)
                                        : 0ULL;
    mmgr_line_put(call, "gate: the code read ");
    mmgr_line_put(call, cubin_safe_name(verdict));
    if (verdict != CUBIN_SAFE)
    {
        mmgr_line_put(call, " at byte ");
        mmgr_line_decimal(call, (unsigned long long)(at), 0u);
    }
    mmgr_line_put(call, ", its register fields bound by ");
    mmgr_line_decimal(call, (unsigned long long)(registers), 0u);
    mmgr_line_put(call, "; the gated list ");
    mmgr_line_put(call, cubin_safe_verdict_ready() ? "loaded" : "not loaded");
    if (placed)
    {
        mmgr_line_put(call, "; the probe ");
        mmgr_line_decimal(call, (unsigned long long)(probe_place), 0u);
        mmgr_line_put(call, ", ");
        mmgr_line_hex(call, (unsigned long long)(low), 16u);
        mmgr_line_put(call, " ");
        mmgr_line_hex(call, (unsigned long long)(high), 16u);
        mmgr_line_put(call, ", ");
        mmgr_line_put(call, cubin_safe_verdict_gated(low, high) ? "in the gated list" : "not in the gated list");
    }
    else
    {
        mmgr_line_put(call, "; the code contains no probe");
    }
    mmgr_line_put(call, "\n");
    cubin_run_account_given(answers, call, panicked);
    if (s_launch_faulted && placed)
    {
        cubin_run_faulted_stored(low, high, listener_cause);
    }
}

// One question carried. Its code, the record `code` named `code_path`, goes in the container of `pattern_size` bytes
// in s_pattern. `query_key` keys its rows. Its kernel is `kernel`, which declares `registers`, over the cases of the
// record `cases`. The launch is as `shape` specifies where `shaped` is not 0, and the call times it over `launches`
// where that is not 0. Its line goes to `answers_path`.
//
// The return is 0 where the call wrote a line. It is 1 where the line is the refusal of a launch by the driver or the
// part, and the context then answers no other question. It is 2 where the call did not reach the inputs, the machine
// or the driver
static int cubin_run_question(const char *kernel, unsigned long long pattern_size, const char *code_path,
                              const QryRecord *code, unsigned long long query_key, unsigned int registers,
                              const QryRecord *cases, const char *answers_path, unsigned int probe_place,
                              unsigned int launches, CubinRunShape shape, int shaped)
{
    VerbaLinea *const answers = &s_answers_line;
    answers->at = 0u;
    s_part_registers = CUBIN_RUN_REGISTERS_UNREAD;
    const unsigned long long input_began = cubin_run_host_now();
    const unsigned long long code_size = cubin_run_code_read(code);
    const int cased = (code_size != 0ULL) && cubin_run_cases_read(cases);
    s_clocks.input += cubin_run_host_now() - input_began;
    if ((pattern_size == 0ULL) || !cased)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "the container, the code or the cases did not read");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 2;
    }
    // a question that names no shape gets blocks of CUBIN_RUN_THREADS, enough to give every case a thread. A launch
    // gives every case a thread, and gives a case each to no more threads than it sizes them for
    shape.blocks = shaped ? shape.blocks : ((s_case_count + CUBIN_RUN_THREADS - 1u) / CUBIN_RUN_THREADS);
    const unsigned long long threads = (unsigned long long)shape.threads * shape.blocks;
    if ((threads < s_case_count) || (threads > CUBIN_RUN_THREADS_MAX))
    {
        mmgr_line_put(answers, "skipped a launch of ");
        mmgr_line_decimal(answers, (unsigned long long)(shape.threads), 0u);
        mmgr_line_put(answers, " threads in ");
        mmgr_line_decimal(answers, (unsigned long long)(shape.blocks), 0u);
        mmgr_line_put(answers, " blocks for ");
        mmgr_line_decimal(answers, (unsigned long long)(s_case_count), 0u);
        mmgr_line_put(answers, " cases\n");
        return cubin_run_member_written(answers, answers_path, QRY_ORDINARY, 0);
    }
    // the call sets the own word of the scheduler here, before the gate and the part. The protocol sent the code as
    // the part accepted it, and named the probe
    const unsigned long long gate_began = cubin_run_host_now();
    cubin_run_safe_word(s_code, code_size, probe_place);
    CubinWrite written;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &written, .bytes = EMBED_SIZEOF(written), .val = 0);
    written.pattern = s_pattern;
    written.pattern_size = pattern_size;
    written.kernel = kernel;
    written.code = s_code;
    written.code_size = code_size;
    written.registers = registers;
    written.exit_count = cubin_exits_find(s_code, code_size, sass_exit_encoding(&s_machine), s_exits, CUBIN_RUN_EXITS);
    written.exits = s_exits;
    const unsigned long long write_began = cubin_run_host_now();
    s_clocks.gate_word += write_began - gate_began;
    unsigned long long size = 0ULL;
    if (!cubin_write(&written, s_container, EMBED_SIZEOF(s_container), &size))
    {
        mmgr_line_put(answers, "skipped not written\n");
        return cubin_run_member_written(answers, answers_path, QRY_ORDINARY, 0);
    }
    // the host reads the code before the driver sees it. The call answers code that breaks a rule of cubin_safe
    // without the part. The count that the kernel of this question allots bounds its register fields (rule 6)
    const unsigned long long rules_began = cubin_run_host_now();
    s_clocks.gate_write += rules_began - write_began;
    unsigned long long at = 0ULL;
    const unsigned int verdict = cubin_safe_image(&s_machine, s_container, size, registers, &at);
    const unsigned long long row_began = cubin_run_host_now();
    s_clocks.gate_rules += row_began - rules_began;
    s_clocks.gate += row_began - gate_began;
    cubin_run_verdict_row(query_key, verdict, at, s_dry);
    s_clocks.passed += cubin_run_host_now() - row_began;
    // a pop that asks for the object of the vendor alone writes no dry record, because the cross reads only the code
    if (s_dry)
    {
        if (s_facets & CUBIN_FACET_VENDOR)
        {
            cubin_run_code_out(answers_path, s_code, code_size);
        }
        if (s_facets != CUBIN_FACET_VENDOR)
        {
            cubin_run_dry_written(code_size, registers, launches, &shape, verdict, at);
        }
    }
    if (verdict != CUBIN_SAFE)
    {
        mmgr_line_put(answers, "skipped ");
        mmgr_line_decimal(answers, (unsigned long long)(verdict), 0u);
        mmgr_line_put(answers, " ");
        mmgr_line_put(answers, cubin_safe_name(verdict));
        mmgr_line_put(answers, " at byte ");
        mmgr_line_decimal(answers, (unsigned long long)(at), 0u);
        mmgr_line_put(answers, "\n");
        return cubin_run_member_written(answers, answers_path, QRY_ORDINARY, 0);
    }
    // a dry run stops here, before the driver. The call answers the question as one that the gate blocked from the
    // part
    if (s_dry)
    {
        mmgr_line_put(answers, "skipped dry, the part taken out\n");
        return cubin_run_member_written(answers, answers_path, QRY_ORDINARY, 0);
    }
    // the safety airlock: a live run reaches the part only with the verdict of the vendor in hand (--gated). Without
    // it, nothing read this code for a fault, and an unread encoding can fault the part and crash the machine. The call
    // blocks it from the part here, and the cross must read it first
    if (!cubin_safe_verdict_ready())
    {
        mmgr_line_put(answers, "skipped no vendor verdict, the cross must read this code before the part\n");
        return cubin_run_member_written(answers, answers_path, QRY_ORDINARY, 0);
    }
    // cubin_safe_image above already caught a probe instruction that the reader of the vendor blocked from the part,
    // where the gate has the verdict (cubin_safe_verdict_gated). The gate blocks the whole code, not the probe alone
    if (!cubin_run_driver_opened(0))
    {
        return 2;
    }
    unsigned long long nanoseconds = 0ULL;
    const CubinRunStatus status = cubin_run_launch(kernel, &shape, launches, &nanoseconds);
    if (status != 0)
    {
        const char *name = EMBED_NULL;
        (void)platform_device_status_named(status, &name);
        char refused[160];
        {
            VerbaLinea buffer_line = mmgr_line_over(refused, EMBED_SIZEOF(refused));
            mmgr_line_put(&buffer_line, "refused ");
            mmgr_line_put(&buffer_line, (name != EMBED_NULL) ? name : "CUDA_ERROR_LAUNCH_FAILED");
            mmgr_line_put(&buffer_line, s_launch_faulted ? " the part faulted" : "");
            (void)mmgr_line_finish(&buffer_line);
        }
        mmgr_line_put(answers, refused);
        mmgr_line_put(answers, "\n");
        const unsigned int outcome = s_launch_timed_out ? CUBIN_RUN_TIMED_OUT
                                     : s_launch_faulted ? CUBIN_RUN_FAULTED
                                                        : CUBIN_RUN_REFUSED;
        cubin_run_launch_row(query_key, outcome, launches, 0ULL, 0ULL, 0ULL, refused);
        // the carrier can lose its mind: a launch faulted the part, or hung past its bound. That is a panic. The
        // program opens the call with the account of every party, and passes the answer with them. Nothing waits on
        // the disk. A refusal that left the part whole is an answer as any other. In both cases the call writes the
        // accounts in the answer, for the conference that the refusal calls
        const int panicked = s_launch_faulted || s_launch_timed_out;
        cubin_run_refusal_written(answers, panicked, code_path, code_size, registers, probe_place, launches, &shape,
                                  name, status, verdict, at);
        return cubin_run_member_written(answers, answers_path, panicked ? QRY_PANIC : QRY_ORDINARY, 1);
    }
    mmgr_line_put(answers, "answered");
    for (unsigned int place = 0u; place < s_case_count; place += 1u)
    {
        mmgr_line_put(answers, " ");
        mmgr_line_hex(answers,
                      (unsigned long long)(((unsigned long long)s_answers[place][1] << 32u) | s_answers[place][0]), 0u);
    }
    mmgr_line_put(answers, "\n");
    // the device address of the cases, which a form that reads the first parameter of the launch answers
    mmgr_line_put(answers, "cases address ");
    mmgr_line_hex(answers, cubin_run_cases_address(), 0u);
    mmgr_line_put(answers, "\n");
    // the own count of the registers of the kernel from the part, beside the count that the question declared. The
    // call reads it from the part, and has the register boundary in hand with no query that walks up to it
    if (s_part_registers != CUBIN_RUN_REGISTERS_UNREAD)
    {
        mmgr_line_put(answers, "registers ");
        mmgr_line_decimal(answers, (unsigned long long)(registers), 0u);
        mmgr_line_put(answers, " ");
        mmgr_line_decimal(answers, (unsigned long long)(s_part_registers), 0u);
        mmgr_line_put(answers, "\n");
    }
    if (launches != 0u)
    {
        mmgr_line_put(answers, "timed ");
        mmgr_line_decimal(answers, (unsigned long long)(launches), 0u);
        mmgr_line_put(answers, " ");
        mmgr_line_decimal(answers, (unsigned long long)(nanoseconds), 0u);
        mmgr_line_put(answers, " ");
        mmgr_line_decimal(answers, (unsigned long long)(s_timed_least), 0u);
        mmgr_line_put(answers, " ");
        mmgr_line_decimal(answers, (unsigned long long)(s_timed_max), 0u);
        mmgr_line_put(answers, "\n");
        if (cubin_run_clock_offset() != 0u)
        {
            mmgr_line_put(answers, "clock address ");
            mmgr_line_hex(answers, (unsigned long long)(cubin_run_clock_offset()), 0u);
            mmgr_line_put(answers, "\n");
        }
    }
    const unsigned long long passed_began = cubin_run_host_now();
    cubin_run_launch_row(query_key, CUBIN_RUN_ANSWERED, launches, (launches != 0u) ? nanoseconds : 0ULL,
                         (launches != 0u) ? s_timed_least : 0ULL, (launches != 0u) ? s_timed_max : 0ULL, "");
    const int filed = cubin_run_member_written(answers, answers_path, QRY_ORDINARY, 0);
    s_clocks.passed += cubin_run_host_now() - passed_began;
    return filed;
}

// the gated list named `name`, loaded into the gate from its blob in the run. With it comes every encoding that
// faulted the part, from the faulted table where the words name one. The run takes the table from the disk the first
// time, and holds every addition after that. The return is 1, or 0 where either did not read
static int cubin_run_verdict_load(const char *name)
{
    const unsigned char *bytes = EMBED_NULL;
    unsigned long long size = 0ULL;
    const unsigned char *faulted = EMBED_NULL;
    unsigned long long faulted_size = 0ULL;
    // the faulted table first: its first read can write it into the run, and the call reads the gated blob after that
    if (((s_faulted_path[0] != '\0') && !qry_member_file_blob(s_faulted_path, &faulted, &faulted_size)) ||
        !qry_member_blob(name, &bytes, &size, EMBED_NULL))
    {
        return 0;
    }
    return cubin_safe_verdict_read((const char *)bytes, size, (const char *)faulted, faulted_size);
}

// The fault telemetry of the part. The file opens the management library and the event log of the system
// by name through the platform. It drains them before a launch, and reads them after it for a fault.

// The fault telemetry of the part, the management layer of the driver (NVML). The program reaches it by name and by its
// own entry points, as it reaches the driver. It compiles against nothing of the vendor toolchain. Rule 8 of cubin_safe
// reads it after each launch: the Xid critical errors that the part stamps against the device
typedef struct
{
    int (*init)(void);
    int (*shutdown)(void);
    int (*device_get)(unsigned int, void **);
    int (*set_create)(void **);
    int (*register_events)(void *, unsigned long long, void *);
    int (*set_wait)(void *, void *, unsigned int);
    int (*set_free)(void *);
} CubinRunTelemetry;

// the event that a wait fills: the handle of the part, the type stamped and its datum. Room past them holds the fields
// that a newer management layer adds, and an older layer reads its shorter event into that same space
typedef struct
{
    void *device;
    unsigned long long event_type;
    unsigned long long event_data;
    unsigned int gpu_instance;
    unsigned int compute_instance;
    unsigned char room[32];
} CubinRunXidEvent;

// The fault telemetry of the part as the own log of the system records it, beside the management layer. It is every
// error that the display driver, the provider nvlddmkm, writes to the System log (transpiler_driver_events_calls.h).
//
// The driver writes each Xid there, whether the program reaches its management layer. The ID of the event is
// its Xid, and its text is what the part did, as
// `Graphics SM Warp Exception on (GPC 1, TPC 0, SM 0): Out Of Range Register`.
//
// The program subscribes to the log once, as the carrier opens. Each launch pulls from the subscription what the
// driver wrote since. Only an error written past the last pull counts against the next launch
static CubinRunTelemetry s_telemetry;
static void *s_telemetry_device = EMBED_NULL;
static void *s_telemetry_set = EMBED_NULL;

// an Xid and the text that the driver wrote of it, recorded against the last launch. The call writes a `;` of the text
// as `,`, because the account of the listener ends in clauses after one
static void cubin_run_xid_stored(unsigned long long xid, const char *text)
{
    if (s_xid_count < CUBIN_RUN_XID_MAX)
    {
        s_xid_data[s_xid_count] = xid;
        {
            VerbaLinea buffer_line = mmgr_line_over(s_xid_text[s_xid_count], EMBED_SIZEOF(s_xid_text[s_xid_count]));
            mmgr_line_put(&buffer_line, text);
            (void)mmgr_line_finish(&buffer_line);
        }
        char *const stored = s_xid_text[s_xid_count];
        for (const char *semicolon = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = stored,
                                                .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = ';');
             semicolon != EMBED_NULL; semicolon = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = semicolon,
                                                             .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = ';'))
        {
            // the search gives a place in the stored text, which the call writes at the same offset
            stored[semicolon - stored] = ',';
        }
    }
    s_xid_count += 1u;
}

// the number `xml` contains in the tag `tag`, past its attributes, or 0 where it contains no such tag
static unsigned long long cubin_run_event_number(const char *xml, const char *tag)
{
    const char *const opened = EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = xml, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                          .other = tag, .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE);
    const char *const closed = (opened != EMBED_NULL) ? EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = opened,
                                                                   .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '>')
                                                      : EMBED_NULL;
    return (closed != EMBED_NULL)
               ? EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = closed + 1, .end = EMBED_NULL, .base = 10)
               : 0ULL;
}

// the text of the error of the driver in `xml`, into `text`, which has room for `room`. It is its second datum, as the
// first is the device, or its first where it holds one alone
static void cubin_run_event_text(const char *xml, char *text, embed_word room)
{
    const char *datum = EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = xml, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                   .other = "<Data>", .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE);
    const char *const second =
        (datum != EMBED_NULL)
            ? EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = datum + 6, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                         .other = "<Data>", .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE)
            : EMBED_NULL;
    datum = (second != EMBED_NULL) ? second : datum;
    const char *const end =
        (datum != EMBED_NULL)
            ? EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = datum, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                         .other = "</Data>", .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE)
            : EMBED_NULL;
    // a datum is far below what an int counts
    {
        VerbaLinea buffer_line = mmgr_line_over(text, room);
        mmgr_line_put_max(&buffer_line, (datum != EMBED_NULL) ? datum + 6 : "",
                          (embed_word)((end != EMBED_NULL) ? (int)(end - datum - 6) : 0));
        (void)mmgr_line_finish(&buffer_line);
    }
}

// An error of the driver that the log of the system gave as its XML, recorded against the launch
// (cubin_run_xid_stored). Its ID is its Xid, and its text is the datum of the error
static void cubin_run_event_heard(const char *xml, void *context)
{
    (void)context;
    char text[CUBIN_RUN_XID_TEXT];
    cubin_run_event_text(xml, text, EMBED_SIZEOF(text));
    cubin_run_xid_stored(cubin_run_event_number(xml, "<EventID"), text);
}

// The management layer of the part, opened, with its Xid critical errors registered on device 0, the device that the
// carrier runs. The return is 1 where it is ready to read. It is 0 where its library, an entry point, or the
// registration is not there. A part that reports no such error still opens, and the wait then only comes back empty
static int cubin_run_management_open(void)
{
#if defined(_WIN32)
    void *const library = platform_library_opened("nvml.dll");
#else
    void *const library = platform_library_opened("libnvidia-ml.so.1");
#endif
    if (library == EMBED_NULL)
    {
        return 0;
    }
    *(void **)&s_telemetry.init = platform_library_symbol(library, "nvmlInit_v2");
    *(void **)&s_telemetry.shutdown = platform_library_symbol(library, "nvmlShutdown");
    *(void **)&s_telemetry.device_get = platform_library_symbol(library, "nvmlDeviceGetHandleByIndex_v2");
    *(void **)&s_telemetry.set_create = platform_library_symbol(library, "nvmlEventSetCreate");
    *(void **)&s_telemetry.register_events = platform_library_symbol(library, "nvmlDeviceRegisterEvents");
    *(void **)&s_telemetry.set_wait = platform_library_symbol(library, "nvmlEventSetWait_v2");
    *(void **)&s_telemetry.set_free = platform_library_symbol(library, "nvmlEventSetFree");
    if ((s_telemetry.init == EMBED_NULL) || (s_telemetry.device_get == EMBED_NULL) ||
        (s_telemetry.set_create == EMBED_NULL) || (s_telemetry.register_events == EMBED_NULL) ||
        (s_telemetry.set_wait == EMBED_NULL))
    {
        return 0;
    }
    if ((s_telemetry.init() != 0) || (s_telemetry.device_get(0u, &s_telemetry_device) != 0) ||
        (s_telemetry.set_create(&s_telemetry_set) != 0) ||
        (s_telemetry.register_events(s_telemetry_device, CUBIN_RUN_XID, s_telemetry_set) != 0))
    {
        return 0;
    }
    s_telemetry_ready = 1;
    return 1;
}

// The part's fault telemetry opened: the management layer's Xid critical errors, and the driver's errors in the
// system's log where the system records one. 1 where either is ready to read, 0 with a warning where neither is
static int cubin_run_telemetry_open(void)
{
    const int management = cubin_run_management_open();
    s_events_ready = driver_events_subscribed();
    const int events = s_events_ready;
    if (!management && !events)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line,
                          "the part's fault telemetry was not reached: rule 8 does not guard this run");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 0;
    }
    return 1;
}

// Every fault already stamped or written read off and thrown away: only one stamped or written after this counts
// against the launch to come. Nothing where the telemetry is not ready
static void cubin_run_telemetry_drain(void)
{
    CubinRunXidEvent event;
    s_xid_count = 0u;
    while (s_telemetry_ready)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &event, .bytes = EMBED_SIZEOF(event), .val = 0);
        if (s_telemetry.set_wait(s_telemetry_set, &event, 0u) != 0)
        {
            break;
        }
    }
    if (s_events_ready)
    {
        (void)driver_events_read(EMBED_NULL, EMBED_NULL);
    }
}

// 1 where the part stamped an Xid critical error, or the driver wrote an error of it to the log of the system. The call
// reads each one with no wait, and records it: the launch that the carrier just carried faulted the part. A launch
// that the driver answered with `status` other than 0 waits for the error of the driver, up to
// CUBIN_RUN_EVENTS_WAIT_MILLISECONDS. The driver writes it as the fault comes back. The return is 0 where the part
// stamped none and the driver wrote none, or the telemetry is not ready
static int cubin_run_telemetry_faulted(CubinRunStatus status)
{
    const unsigned int before = s_xid_count;
    CubinRunXidEvent event;
    while (s_telemetry_ready)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &event, .bytes = EMBED_SIZEOF(event), .val = 0);
        if (s_telemetry.set_wait(s_telemetry_set, &event, 0u) != 0)
        {
            break;
        }
        if ((event.event_type & CUBIN_RUN_XID) != 0ULL)
        {
            cubin_run_xid_stored(event.event_data, "");
        }
    }
    const unsigned int stamped = s_xid_count;
    for (unsigned int waited = 0u; s_events_ready; waited += 25u)
    {
        (void)driver_events_read(cubin_run_event_heard, EMBED_NULL);
        if ((s_xid_count != stamped) || (status == 0) || (waited >= CUBIN_RUN_EVENTS_WAIT_MILLISECONDS))
        {
            break;
        }
        platform_paused(25ULL);
    }
    return s_xid_count != before;
}

// The launch. It holds the host's clock and its turn given up, and the launch bounded and timed. Also the
// answers read, the container out, and a dry run written.

// the host's clock in nanoseconds, from a start of its own and only ever read against itself
static unsigned long long cubin_run_host_now(void)
{
    return platform_clock_ns();
}

// the host's turn given up while the part runs, so that reading the stop event does not occupy the processor
static void cubin_run_host_yield(void)
{
    platform_paused(0ULL);
}

// the memory of the part that a launch takes, allotted once and kept at the largest size that a question of the
// process needs. It holds the cases, a word for each thread, and the room where each thread writes its answer
static void *s_in = EMBED_NULL;

static embed_word s_in_room = 0u;

static void *s_out = EMBED_NULL;

static embed_word s_out_room = 0u;

// the shared region of a question that names one, which every thread of its launch can reach. The carrier takes it and
// keeps it as it does the cases, and fills it with CUBIN_RUN_FILL before each answered launch
static void *s_shared = EMBED_NULL;

static embed_word s_shared_room = 0u;

static unsigned long long cubin_run_cases_address(void)
{
    // the device pointer is the address that the kernel reads as its first parameter, and an embed_address holds it
    return (unsigned long long)(embed_address)s_in;
}

// The memory of the part at `*address`, `*room` bytes of it, grown to `needed`. The call gives it back and takes it
// again where it is smaller, and keeps it where it is not. The cell outlasts each question and grows across them,
// and the process alone holds its life: the persistent tier of the pool of the device. 0, or
// CUBIN_RUN_STATUS_OUT_OF_MEMORY where the pool refuses it
static CubinRunStatus cubin_run_room(void **address, embed_word *room, embed_word needed)
{
    if (*room >= needed)
    {
        return 0;
    }
    platform_device_given(*address, platform_place_g_program_owner);
    *address = EMBED_NULL;
    *room = 0u;
    const int taken = platform_device_room_taken(needed, platform_place_g_program_owner, 0, address);
    *room = taken ? needed : 0u;
    return taken ? 0 : CUBIN_RUN_STATUS_OUT_OF_MEMORY;
}

// One launch of `function` over `arguments` under rule 7 of cubin_safe. It runs alone between the two fences of a
// bounded launch of the platform, which stamp the clock of the part (theory/crossing, Crossing/Fence.lean). The call
// reads the done word of the second fence with no wait on it. It reads until the part reaches it, the driver gives
// an error, or CUBIN_SAFE_LAUNCH_BOUND passes on the host clock. Its block latency in nanoseconds goes into
// `nanoseconds`.
//
// The return is 0, or the status that the driver gave. It is CUDA_ERROR_LAUNCH_TIMEOUT where the launch broke the
// rule, by the own timeout of the driver or by the bound
static CubinRunStatus cubin_run_bounded(void *function, void **arguments, const CubinRunShape *shape,
                                        unsigned long long *nanoseconds)
{
    *nanoseconds = 0ULL;
    if (s_launch_timed_out)
    {
        return CUBIN_SAFE_STATUS_LAUNCH_TIMEOUT;
    }
    // every fault already stamped thrown away first; only one the launch to come stamps then counts against it (rule 8)
    const unsigned long long drain_began = cubin_run_host_now();
    cubin_run_telemetry_drain();
    const unsigned long long launch_began = cubin_run_host_now();
    s_clocks.telemetry += launch_began - drain_began;
    PlatformDeviceBounded bounded;
    CubinRunStatus status =
        platform_device_bounded_launched(function, shape->blocks, shape->threads, 0u, arguments, &bounded)
            ? 0
            : ((bounded.status != 0) ? bounded.status : CUBIN_SAFE_STATUS_LAUNCH_FAILED);
    const unsigned long long began = cubin_run_host_now();
    unsigned long long waited = 0ULL;
    // The loop ends on its condition, and each early end clears its flag.
    int going = 1;
    while (going && (status == 0))
    {
        const int reached = platform_device_bounded_reached(&bounded);
        waited = cubin_run_host_now() - began;
        if (reached)
        {
            going = 0;
            continue;
        }
        // a stream with no work left answers 0 before the done word reaches the host, which the call reads again
        const CubinRunStatus answered = (bounded.status == 0) ? CUBIN_SAFE_STATUS_NOT_READY : bounded.status;
        if ((answered != CUBIN_SAFE_STATUS_NOT_READY) || (cubin_safe_launch(answered, waited) != CUBIN_SAFE))
        {
            status = answered;
            going = 0;
            continue;
        }
        cubin_run_host_yield();
    }
    // rule 8: the call reads the fault telemetry of the part, and the own word of the driver on the stop event with
    // it. A launch that faulted the part halts the process, and the program answers it as refused. The error of the
    // driver names it. Where only the stamp caught it, the name is a failed launch
    const unsigned long long faulted_began = cubin_run_host_now();
    s_clocks.launch += faulted_began - launch_began;
    const int faulted = cubin_run_telemetry_faulted(status);
    s_clocks.telemetry += cubin_run_host_now() - faulted_began;
    if (cubin_safe_fault(faulted, status) == CUBIN_SAFE_LAUNCH_FAULT)
    {
        s_launch_timed_out = 1;
        s_launch_faulted = 1;
        return (status != 0) ? status : CUBIN_SAFE_STATUS_LAUNCH_FAILED;
    }
    if (cubin_safe_launch(status, waited) != CUBIN_SAFE)
    {
        s_launch_timed_out = 1;
        return CUBIN_SAFE_STATUS_LAUNCH_TIMEOUT;
    }
    // the time between the stamps of the two fences bounds the run of the launch (stamps_bound)
    *nanoseconds = (status == 0) ? platform_device_bounded_nanoseconds() : 0ULL;
    return status;
}

// `launches` launches of `function` over `arguments`, one at a time, each under rule 7 of cubin_safe. The call sums
// their block latencies into `nanoseconds`, and puts the least and the max of them into s_timed_least and
// s_timed_max. The return is 0, or the status that the driver gave the first launch that did not return clean. The
// call launches none after it. The timer belongs to the part and not to the host, and counts the same at any clock of
// the multiprocessors of the part
static CubinRunStatus cubin_run_timed(void *function, void **arguments, const CubinRunShape *shape,
                                      unsigned int launches, unsigned long long *nanoseconds)
{
    CubinRunStatus status = 0;
    *nanoseconds = 0ULL;
    s_timed_least = 0ULL;
    s_timed_max = 0ULL;
    for (unsigned int launch = 0u; (status == 0) && (launch < launches); launch += 1u)
    {
        unsigned long long latency = 0ULL;
        // the timer register read before and after the launch where one is open: the launch's cost is its
        // advance, in the clock's own count. Otherwise the time between the stamps of the fences
        unsigned int before = 0u;
        unsigned int after = 0u;
        const int clocked = cubin_run_clock_read(&before);
        status = cubin_run_bounded(function, arguments, shape, &latency);
        if ((status == 0) && clocked && cubin_run_clock_read(&after))
        {
            latency = (unsigned long long)(after - before);
        }
        if (status == 0)
        {
            *nanoseconds += latency;
            s_timed_least = ((launch == 0u) || (latency < s_timed_least)) ? latency : s_timed_least;
            s_timed_max = (latency > s_timed_max) ? latency : s_timed_max;
        }
    }
    return status;
}

// The answers, read as the kernel wrote them into `written`. Before the launch, the room of `count` threads holds
// CUBIN_RUN_FILL_WORD. Every thread writes its answer one stride from the thread before it. The writes reach
// `(count - 1)` strides plus the words that one thread writes. The stride is that reach over the count, rounded up. The
// words that a thread writes are what the write of the last thread adds past the strides before it.
//
// That is true where the room that a thread leaves past what it writes is less than the count of threads. It must also
// be true that the last word that the last thread writes differs from the fill. The answer of each case goes into
// s_answers. It is the first two words that its thread wrote, with a word that it did not write read as 0
static void cubin_run_answers_read(const unsigned int *written, unsigned int count)
{
    unsigned long long reach = (unsigned long long)count * CUBIN_RUN_OUT_ROOM;
    while ((reach > 0ULL) && (written[reach - 1ULL] == CUBIN_RUN_FILL_WORD))
    {
        reach -= 1ULL;
    }
    const unsigned long long stride = (reach + count - 1ULL) / count;
    const unsigned long long words = (stride != 0ULL) ? (reach - ((unsigned long long)(count - 1u) * stride)) : 0ULL;
    for (unsigned int place = 0u; place < s_case_count; place += 1u)
    {
        for (unsigned int word = 0u; word < CUBIN_RUN_OUT_WORDS; word += 1u)
        {
            s_answers[place][word] = (word < words) ? written[((unsigned long long)place * stride) + word] : 0u;
        }
    }
}

// The container in s_container, loaded, with its kernel launched as `shape` specifies. Every thread gets a case: thread
// t takes case t of the cases, taken round. The answer of each case goes into s_answers as the kernel wrote it. Where
// `launches` is not 0, the call times that many launches after it into `nanoseconds`. The return is 0, or the status
// that the driver gave. The process holds its tessera job from its first question, and the launch goes to the part at
// once
static CubinRunStatus cubin_run_launch(const char *kernel, const CubinRunShape *shape, unsigned int launches,
                                       unsigned long long *nanoseconds)
{
    void *module = EMBED_NULL;
    void *function = EMBED_NULL;
    unsigned int count = shape->threads * shape->blocks;
    const embed_word in_bytes = (embed_word)count * EMBED_SIZEOF(s_cases[0]);
    const embed_word out_bytes = (embed_word)count * CUBIN_RUN_OUT_ROOM * EMBED_SIZEOF(unsigned int);
    // the cases given and the words written end with this call: cells of the temporary tier
    unsigned int (*const given)[CUBIN_RUN_IN_WORDS] =
        platform_cell_taken(in_bytes, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const written =
        platform_cell_taken(out_bytes, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if ((given == EMBED_NULL) || (written == EMBED_NULL))
    {
        platform_cell_released(given, platform_place_g_program_owner);
        platform_cell_released(written, platform_place_g_program_owner);
        return -1;
    }
    for (unsigned int thread = 0u; thread < count; thread += 1u)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = given[thread], .src = s_cases[thread % s_case_count],
                   .bytes = EMBED_SIZEOF(s_cases[0]));
    }
    const unsigned long long load_began = cubin_run_host_now();
    // the platform reaches the driver and the primary context of the part once for the process
    CubinRunStatus status = 0;
    if (!platform_device_library_loaded(s_container, &module) ||
        !platform_device_library_kernel(module, kernel, &function))
    {
        status = (platform_device_status_last() != 0) ? platform_device_status_last() : CUBIN_RUN_STATUS_UNKNOWN;
    }
    if (status == 0)
    {
        // the count of the registers that the kernel allots, as the part counts it, read from the loaded kernel
        // before any launch
        PlatformDeviceKernelFacts facts;
        s_part_registers =
            platform_device_kernel_facts_read(function, &facts) ? facts.registers : CUBIN_RUN_REGISTERS_UNREAD;
    }
    const unsigned long long memory_began = cubin_run_host_now();
    s_clocks.load += memory_began - load_began;
    status = (status == 0) ? cubin_run_room(&s_in, &s_in_room, in_bytes) : status;
    status = (status == 0) ? cubin_run_room(&s_out, &s_out_room, out_bytes) : status;
    status =
        ((status == 0) && !platform_device_crossed_into(s_in, given, in_bytes)) ? CUBIN_RUN_STATUS_UNKNOWN : status;
    platform_cell_released(given, platform_place_g_program_owner);
    status = ((status == 0) && !platform_device_filled(s_out, CUBIN_RUN_FILL, out_bytes)) ? CUBIN_RUN_STATUS_UNKNOWN
                                                                                          : status;
    // the shared region where the shape names one. A question with none gets 0 as the fourth parameter, and the cross
    // passes no access through it
    const embed_word shared_bytes = (embed_word)shape->shared;
    status = ((status == 0) && (shared_bytes != 0u)) ? cubin_run_room(&s_shared, &s_shared_room, shared_bytes) : status;
    status = ((status == 0) && (shared_bytes != 0u) && !platform_device_filled(s_shared, CUBIN_RUN_FILL, shared_bytes))
                 ? CUBIN_RUN_STATUS_UNKNOWN
                 : status;
    void *shared = (shared_bytes != 0u) ? s_shared : EMBED_NULL;
    s_clocks.memory += cubin_run_host_now() - memory_began;
    void *arguments[] = {&s_in, &s_out, &count, &shared};
    unsigned long long answered_latency = 0ULL;
    status = (status == 0) ? cubin_run_bounded(function, arguments, shape, &answered_latency) : status;
    if (s_launch_timed_out)
    {
        platform_cell_released(written, platform_place_g_program_owner);
        *nanoseconds = 0ULL;
        return status;
    }
    const unsigned long long read_began = cubin_run_host_now();
    status =
        ((status == 0) && !platform_device_crossed_out(written, s_out, out_bytes)) ? CUBIN_RUN_STATUS_UNKNOWN : status;
    if (status == 0)
    {
        cubin_run_answers_read(written, count);
    }
    platform_cell_released(written, platform_place_g_program_owner);
    s_clocks.memory += cubin_run_host_now() - read_began;
    *nanoseconds = 0ULL;
    status = ((status == 0) && (launches != 0u)) ? cubin_run_timed(function, arguments, shape, launches, nanoseconds)
                                                 : status;
    if (s_launch_timed_out)
    {
        return status;
    }
    // the module of the question, given back, so that a process that carries many loads the code of one question at
    // a time. The call keeps the memory that its launch took for the next question
    const unsigned long long freed_began = cubin_run_host_now();
    platform_device_library_unloaded(module);
    s_clocks.memory += cubin_run_host_now() - freed_began;
    return status;
}

static int cubin_run_driver_opened(int standby)
{
    if (s_driver_opened)
    {
        return 1;
    }
    PlatformDeviceFacts facts;
    if (!platform_device_facts_read(&facts))
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "the driver was not reached");
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
        return 0;
    }
    // the process is one job on the tessera daemon from here to its end. The facts above took the device storage, and
    // the daemon counts it as located. A job that the daemon refuses stops the run, and the note gives why
    if (!cubin_run_job_admitted(standby))
    {
        return 0;
    }
    // the fault telemetry of the part, opened beside the platform, for rule 8 to read after each launch. Where it is
    // not there, a run goes on under rule 7 alone, and prints the warning
    cubin_run_telemetry_open();
    s_driver_opened = 1;
    // the teacher starts its carriers on standby after this record (QRY_CARRIER_OPENED)
    if (!standby)
    {
        (void)qry_member_append(QRY_CARRIER_OPENED, "", 0ULL, QRY_ORDINARY);
    }
    return 1;
}

// The code as it would reach the part, `size` bytes of it, passed as the blob of the run named as `answers_path` with
// .code for its extension. It is the object of the --diff-output-against-vendor facet, for the cross to read against
// the own disassembler of the vendor. It is the code after the safety word, the code section of the container, passed
// whatever the verdict of the gate. The call also passes a question that the gate blocked
static void cubin_run_code_out(const char *answers_path, const unsigned char *code, unsigned long long size)
{
    char path[CUBIN_RUN_LINE];
    const char *const dot = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = answers_path,
                                       .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '.');
    const int stem = (dot != EMBED_NULL) ? (int)(dot - answers_path)
                                         : (int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = answers_path,
                                                           .cap = PLATFORM_TEXT_TO_TERMINATOR);
    {
        VerbaLinea buffer_line = mmgr_line_over(path, EMBED_SIZEOF(path));
        mmgr_line_put_max(&buffer_line, answers_path, (embed_word)(stem));
        mmgr_line_put(&buffer_line, ".code");
        (void)mmgr_line_finish(&buffer_line);
    }
    qry_member_append(path, code, size, QRY_ORDINARY);
}

// What a dry run would pass the part, a record for each question. It has the shape of the question, the verdict of the
// gate, its cases, and each place of its code. With the --query facet, the call writes every place. Without it, it
// writes only the places that differ from the first question of the run, read back as our reader reads them. The call
// stores the code of the first question as dry_base.bin, and writes every place of it. The record is a blob dry.txt of
// the run, a blob for each question, and the base, the blob dry_base.bin
static void cubin_run_dry_written(unsigned long long code_size, unsigned int registers, unsigned int launches,
                                  const CubinRunShape *shape, unsigned int verdict, unsigned long long at)
{
    const char *const path = "dry.txt";
    const char *const base_path = "dry_base.bin";
    VerbaLinea *const dry = &s_dry_line;
    mmgr_line_put(dry, "question: ");
    mmgr_line_decimal(dry, (unsigned long long)(code_size), 0u);
    mmgr_line_put(dry, " bytes of code, ");
    mmgr_line_decimal(dry, (unsigned long long)(registers), 0u);
    mmgr_line_put(dry, " registers, ");
    mmgr_line_decimal(dry, (unsigned long long)(shape->threads), 0u);
    mmgr_line_put(dry, " threads in ");
    mmgr_line_decimal(dry, (unsigned long long)(shape->blocks), 0u);
    mmgr_line_put(dry, " blocks, ");
    mmgr_line_decimal(dry, (unsigned long long)(shape->shared), 0u);
    mmgr_line_put(dry, " shared bytes, ");
    mmgr_line_decimal(dry, (unsigned long long)(launches), 0u);
    mmgr_line_put(dry, " launches, ");
    mmgr_line_decimal(dry, (unsigned long long)(s_case_count), 0u);
    mmgr_line_put(dry, " cases; the gate: ");
    mmgr_line_put(dry, cubin_safe_name(verdict));
    if (verdict != CUBIN_SAFE)
    {
        mmgr_line_put(dry, " at byte ");
        mmgr_line_decimal(dry, (unsigned long long)(at), 0u);
    }
    // the first two words of each case, the first 64 cases where a question contains more
    mmgr_line_put(dry, "\n  cases");
    for (unsigned int place = 0u; (place < s_case_count) && (place < 64u); place += 1u)
    {
        mmgr_line_put(dry, " ");
        mmgr_line_hex(dry, (unsigned long long)(s_cases[place][0]), 0u);
        mmgr_line_put(dry, ",");
        mmgr_line_hex(dry, (unsigned long long)(s_cases[place][1]), 0u);
    }
    mmgr_line_put(dry, (s_case_count > 64u) ? " ..." : "");
    mmgr_line_put(dry, "\n");
    // the base, read from the run once a process, or the code of this question where the run holds none
    static unsigned char s_base[CUBIN_RUN_BYTES];
    static unsigned long long s_base_size = 0ULL;
    static int s_base_read = 0;
    if (!s_base_read)
    {
        s_base_size = cubin_run_input(base_path, s_base, EMBED_SIZEOF(s_base));
        s_base_read = 1;
    }
    // the question that makes the base writes every place, and each later question differs from it
    const unsigned long long base_size = s_base_size;
    if ((s_base_size == 0ULL) && (code_size != 0ULL) && (code_size <= EMBED_SIZEOF(s_base)))
    {
        qry_member_append(base_path, s_code, code_size, QRY_ORDINARY);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_base, .src = s_code, .bytes = (embed_word)code_size);
        s_base_size = code_size;
    }
    for (unsigned long long place = 0ULL; (place + 16ULL) <= code_size; place += 16ULL)
    {
        const int base_matches =
            ((place + 16ULL) <= base_size) &&
            (EMBED_CALL(memor.cmp, MemoriaCfg, .src = &s_code[place], .other = &s_base[place], .bytes = 16u) == 0);
        if (base_matches && !(s_facets & CUBIN_FACET_QUERY))
        {
            continue;
        }
        const unsigned long long low =
            EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &s_code[place], .width = MMGR_ENDIAN_64);
        const unsigned long long high =
            EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &s_code[place + 8u], .width = MMGR_ENDIAN_64);
        char text[256];
        if (!sass_encoding_read(&s_machine, low, high, place, text, EMBED_SIZEOF(text)))
        {
            VerbaLinea buffer_line = mmgr_line_over(text, EMBED_SIZEOF(text));
            mmgr_line_put(&buffer_line, "no form");
            (void)mmgr_line_finish(&buffer_line);
        }
        mmgr_line_put(dry, "  ");
        mmgr_line_hex(dry, (unsigned long long)(place), 4u);
        mmgr_line_put(dry, "  ");
        mmgr_line_hex(dry, (unsigned long long)(low), 16u);
        mmgr_line_put(dry, " ");
        mmgr_line_hex(dry, (unsigned long long)(high), 16u);
        mmgr_line_put(dry, "  ");
        mmgr_line_put(dry, text);
        mmgr_line_put(dry, "\n");
    }
    cubin_run_member_written(dry, path, QRY_ORDINARY, 0);
}
