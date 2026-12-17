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
#include "../../../../../includes/error_frame/error_note.h"
#include "../../../../../includes/platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "cubin_run/cubin_run_internal.h"
#include "memoria_operor/memoria_operor.h"

// The pool of the program. It holds the vendor's tables for the gate on the persistent tier, about 20 MB for sm_86. It
// also holds the staging region of the device, 16 MiB, and the cells of a round. The default pool of 64 MiB does not
// hold the three together
const unsigned long long g_program_pool_bytes = 1ULL << 27u;

// The stack of each device thread of the carrier. The system keeps it for every thread that the part holds at once.
// The code of a question has no calls, and the widest frame of the platform, that of cellul.find, takes 1344 bytes on
// sm_86. Thus 2 KiB keeps the carrier near 140 MiB of stack on sm_86, and carriers on standby fit beside it
const unsigned long long g_device_stack_bytes = 2048ULL;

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
    const unsigned char *lessons = NULL;
    unsigned long long lessons_size = 0ULL;
    return !qry_member_blob(name, &lessons, &lessons_size, NULL) ||
           cubin_safe_admitted_read((const char *)lessons, lessons_size);
}

// `name` kept in `kept`, which has room for CUBIN_RUN_INPUT_NAME. The return is 1, or 0 with the reason printed where
// it does not fit
static int cubin_run_name_kept(char *kept, const char *name)
{
    const size_t length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR);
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
    while ((carried == 0) && !s_launch_timed_out && cubin_run_line(&list, line, sizeof(line)))
    {
        static CubinRunListLine s_parsed;
        if (!cubin_run_list_line(line, &s_parsed))
        {
            continue;
        }
        const QryRecord *code = NULL;
        const QryRecord *cases = NULL;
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
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_clocks, .bytes = sizeof(s_clocks), .val = 0);
    return length;
}

// 1 where the name of `record` is `name`
static int cubin_run_record_named(const QryRecord *record, const char *name)
{
    const size_t length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR);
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
        const QryRecord *record = NULL;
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
    const size_t length =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = s_standby_serial, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    unsigned long long at = s_standby_place;
    for (;;)
    {
        const QryRecord *record = NULL;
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
    if (s_run == NULL)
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
            s_standby_place = EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = words[3], .end = NULL, .base = 10);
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
        cubin_pattern_read(words[2], s_pattern, sizeof(s_pattern), kernel, sizeof(kernel));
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
    // the vendor's instruction set for the part, where the tables step pulled it. It gives the gate's rule 13, and the
    // longest stall of a probe that the safety word and rule 2 read
    cubin_safe_tables_read(s_machine.part);
    // the clock the part named beside the machine file, where it names one and the listener answers. A dry run takes
    // the part out, and opens nothing of it
    if (!s_dry)
    {
        cubin_run_clock_open(words[1]);
    }
    const CubinRunShape unshaped = {CUBIN_RUN_THREADS, 1u, 0u};
    if (!listed)
    {
        const unsigned int place =
            (unsigned int)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = words[7], .end = NULL, .base = 10);
        const unsigned int launches = (count >= 9) ? (unsigned int)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg,
                                                                              .src = words[8], .end = NULL, .base = 10)
                                                   : 0u;
        // a shape is its threads and its blocks, and the bytes of its shared region where a twelfth word names them
        const int shaped = (count >= 11);
        const CubinRunShape shape = {shaped ? (unsigned int)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg,
                                                                       .src = words[9], .end = NULL, .base = 10)
                                            : CUBIN_RUN_THREADS,
                                     shaped ? (unsigned int)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg,
                                                                       .src = words[10], .end = NULL, .base = 10)
                                            : 1u,
                                     (count == 12) ? (unsigned int)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg,
                                                                              .src = words[11], .end = NULL, .base = 10)
                                                   : 0u};
        unsigned long long query_key = 0ULL;
        unsigned long long cases_place = 0ULL;
        const QryRecord *const code = cubin_run_latest(words[3], &query_key);
        const QryRecord *const cases = cubin_run_latest(words[5], &cases_place);
        const int carried = cubin_run_question(
            kernel, pattern_size, words[3], code, query_key,
            (unsigned int)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = words[4], .end = NULL, .base = 10),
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
