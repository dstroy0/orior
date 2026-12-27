// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// tessera_run_main.c: tessera_run's main
// the internal header comes first, since it sets the macros of the system before any header
#include "tessera_run_internal.h"

#include "../../base/error_frame/error_note.h"
#include "../../base/exact_types/integers/exact_word.h"
#include "../../platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

_Alignas(8) static const
    char s_run_usage[] = "  tessera_run: --processors <count> [--name <text>] [--child] -- <command> [arguments]\n"
                         "  tessera_run: --parent <records> [--name <text>] -- <command> [arguments]\n";
_Alignas(8) static const
    char s_run_unsubmitted[] = "  tessera_run: the job could not be submitted (its signum, or the daemon's place)\n";

int program_main(int count, char **arguments)
{
    RunRequest request;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &request, .bytes = EMBED_SIZEOF(request), .val = 0);
    if (!run_arguments(count, arguments, &request))
    {
        {
            const char *const error_text = s_run_usage;
            platform_terminal_write(1, error_text,
                                    (unsigned long long)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = error_text,
                                                                   .cap = PLATFORM_TEXT_TO_TERMINATOR));
        }
        return RUN_FAILED;
    }
    const unsigned long long affinity = tessera_self_host_mask();
    // a processor count is at max sixty-four, represented whole
    const unsigned long long given = (unsigned long long)exact_word_population(affinity);
    if ((affinity == 0ULL) || (request.processors > given))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  tessera_run: requests ");
            mmgr_line_decimal(&engine_note.line, request.processors, 1u);
            mmgr_line_put(&engine_note.line, " processors, and the host gives jobs ");
            mmgr_line_decimal(&engine_note.line, given, 1u);
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return RUN_FAILED;
    }
    const char *const label = (request.name != EMBED_NULL) ? request.name : arguments[request.command];
    if (request.parent != EMBED_NULL)
    {
        return run_child(&request, arguments, count, affinity, label);
    }
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    TesseraJobSubmit submit;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &submit, .bytes = EMBED_SIZEOF(submit), .val = 0);
    if (!run_signum(&request, arguments, count, &submit.signum, &error))
    {
        {
            const char *const error_text = s_run_unsubmitted;
            platform_terminal_write(1, error_text,
                                    (unsigned long long)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = error_text,
                                                                   .cap = PLATFORM_TEXT_TO_TERMINATOR));
        }
        return RUN_FAILED;
    }
    submit.declared = request.processors * TESSERA_HOST_PROCESSOR;
    submit.grace_microseconds = RUN_RUNNING_MICROSECONDS;
    submit.sweep_microseconds = RUN_SWEEP_MICROSECONDS;
    // a request does not reserve the processors that it names past the tracked peak of the signum. The job waits only
    // for capacity. It still reserves the tracked peak where that is more than it named
    submit.override_budget = 1u;
    submit.error = &error;
    const unsigned long long submitted_at = run_now();
    TesseraClient *client = EMBED_NULL;
    TesseraTicket ticket;
    if (tessera_job_submit(&submit, &client, &ticket) != 0L)
    {
        {
            // the endpoint of the system's daemon, which its service makes
            char endpoint[ENGINE_PATH_CAPACITY];
            const int named = tessera_path_endpoint(endpoint, EMBED_SIZEOF(endpoint));
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  tessera_run: ");
            mmgr_line_put(&engine_note.line, label);
            mmgr_line_put(&engine_note.line, " was not admitted by the system's daemon (");
            mmgr_line_put(&engine_note.line, named ? endpoint : "no endpoint");
            // the error of the refusal: its type, its module, the line of the module that raised it, and its status
            mmgr_line_put(&engine_note.line, "), error type ");
            mmgr_line_decimal(&engine_note.line, (unsigned int)error.type, 1u);
            mmgr_line_put(&engine_note.line, ", module ");
            mmgr_line_decimal(&engine_note.line, (unsigned int)error.module, 1u);
            mmgr_line_put(&engine_note.line, ", line ");
            mmgr_line_decimal(&engine_note.line, error.site, 1u);
            mmgr_line_put(&engine_note.line, ", status ");
            mmgr_line_decimal_signed(&engine_note.line, error.status);
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return RUN_FAILED;
    }
    const unsigned long long waited = run_now() - submitted_at;
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "  tessera_run: ");
        mmgr_line_put(&engine_note.line, label);
        mmgr_line_put(&engine_note.line, " admitted after ");
        mmgr_line_decimal(&engine_note.line, waited / RUN_MILLION, 1u);
        mmgr_line_put(&engine_note.line, ".");
        mmgr_line_decimal(&engine_note.line, (waited % RUN_MILLION) / RUN_THOUSAND, 3u);
        mmgr_line_put(&engine_note.line, " s, ");
        mmgr_line_decimal(&engine_note.line, ticket.granted / TESSERA_HOST_PROCESSOR, 1u);
        mmgr_line_put(&engine_note.line, ".");
        mmgr_line_decimal(&engine_note.line, ticket.granted % TESSERA_HOST_PROCESSOR, 3u);
        mmgr_line_put(&engine_note.line, " of ");
        mmgr_line_decimal(&engine_note.line, given, 1u);
        mmgr_line_put(&engine_note.line, " processors reserved, on processors 0x");
        mmgr_line_hex(&engine_note.line, affinity, 1u);
        mmgr_line_put(&engine_note.line, " at below normal priority");
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
    }
    RunChannel channel;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &channel, .bytes = EMBED_SIZEOF(channel), .val = 0);
    int started_count = count - request.command;
    char **const watched = run_channel_open(&channel, &request, arguments + request.command, count - request.command,
                                            &submit.signum, &started_count);
    char *const *const words = (watched != EMBED_NULL) ? watched : (arguments + request.command);
    PlatformProgram child;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &child, .bytes = EMBED_SIZEOF(child), .val = 0);
    int code = RUN_NOT_STARTED;
    // the whole processors of the reservation, and never none. A job reserves its tracked peak where that is more than
    // it named. The command can run on the count of whole ones in it
    const unsigned long long whole = ticket.granted / TESSERA_HOST_PROCESSOR;
    char job_text[24];
    VerbaLinea job_line = mmgr_line_over(job_text, EMBED_SIZEOF(job_text));
    mmgr_line_decimal(&job_line, ticket.identity, 1u);
    const int job_named =
        (mmgr_line_finish(&job_line) != 0ULL) && platform_environment_set(TESSERA_JOB_VARIABLE, job_text);
    if (!job_named || !run_processors_named((whole != 0ULL) ? whole : 1ULL))
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "  tessera_run: the job and the processors granted were not passed on to ");
        mmgr_line_put(&engine_note.line, label);
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
    }
    const unsigned long long started = run_now();
    if (run_start(&child, words, started_count, affinity, &channel))
    {
        run_wait(&child, &channel, client, &ticket, &error);
        code = run_finish(&child);
    }
    else
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "  tessera_run: ");
        mmgr_line_put(&engine_note.line, arguments[request.command]);
        mmgr_line_put(&engine_note.line, " could not be started");
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
    }
    platform_cell_released(watched, platform_place_g_program_owner);
    run_channel_close(&channel);
    const unsigned long long ran = run_now() - started;
    if (tessera_job_release(client, &ticket, &error) == 0L)
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "  tessera_run: ");
        mmgr_line_put(&engine_note.line, label);
        mmgr_line_put(&engine_note.line, " released after ");
        mmgr_line_decimal(&engine_note.line, ran / RUN_MILLION, 1u);
        mmgr_line_put(&engine_note.line, ".");
        mmgr_line_decimal(&engine_note.line, (ran % RUN_MILLION) / RUN_THOUSAND, 3u);
        mmgr_line_put(&engine_note.line, " s, exit ");
        mmgr_line_decimal_signed(&engine_note.line, code);
        mmgr_line_put(&engine_note.line, ", peak ");
        mmgr_line_decimal(&engine_note.line, ticket.last_peak / TESSERA_HOST_PROCESSOR, 1u);
        mmgr_line_put(&engine_note.line, ".");
        mmgr_line_decimal(&engine_note.line, ticket.last_peak % TESSERA_HOST_PROCESSOR, 3u);
        mmgr_line_put(&engine_note.line, " processors");
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
    }
    else
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "  tessera_run: ");
        mmgr_line_put(&engine_note.line, label);
        mmgr_line_put(&engine_note.line, " ended with exit ");
        mmgr_line_decimal_signed(&engine_note.line, code);
        mmgr_line_put(&engine_note.line, ", and the daemon did not answer its release");
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
    }
    return code;
}
