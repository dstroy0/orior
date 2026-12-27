// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
//
// tessera end to end: the client against the system's daemon, on this device. The run starts the daemon, and its own
// folder is the sole argument here. No client starts a daemon.
//
// The daemon reserves each job its declaration over the bytes that its process already occupied as it requested. The
// daemon measures those bytes and reports them on admission. The process takes its whole device pool before its first
// submit, and the job's take comes from inside that pool. Thus the job does not grow past its declaration. The daemon
// records its peak under its signum.
//
// The budget weighs the whole need of a job, what its process holds and its declaration, against that peak. The
// daemon prompts a job of the same signum that declares more on top, and the override admits it. A job that declares
// nothing on top is within the peak, and it starts at once.
//
// A job over it again that gives no answer stays reserved past its grace time, and the daemon counts it lost. Its
// ticket names the lost and found place, a folder of the user's own. The precalc saved there releases it. The daemon
// seals its own ticket in the daemon's folder, and the ticket holds the precalc note.
//
// tessera_history_test checks the history's seal, since a test cannot end the system's daemon.
#include "../../../../../includes/codecs/obsignatio/obsignatio.h"
#include "../../../../../includes/compute/tessera/tessera.h"
#include "../../../../../includes/platform/platform.h"

#include "../../../../../includes/platform/platform_device.h"
#include "memoria_operor/memoria_operor.h"

#if defined(_WIN32)
#define NOMINMAX
#include <windows.h>
#else

#include "../../../../../includes/platform/posix/posix_kernel.h"
#endif

#define JOB_TEST_DECLARED (64ULL << 20u)
#define JOB_TEST_BYTES (256ULL << 20u)

// The pool of the device that the test defines, twice the default. The test takes one cell of the whole default, and
// the pool's own records need room beside that cell
extern "C" unsigned long long device_pool_bytes(void)
{
    return 2ULL * PLATFORM_DEVICE_POOL_BYTES;
}

static unsigned long long s_job_checks = 0ULL;
static unsigned long long s_job_failed = 0ULL;

static void job_check(int passed, const char *what)
{
    s_job_checks += 1ULL;
    if (!passed)
    {
        s_job_failed += 1ULL;
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  FAILED: ");
            mmgr_line_put(output_line, what);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
}

static void job_sleep_milliseconds(unsigned int milliseconds)
{
    platform_paused((unsigned long long)milliseconds);
}

static unsigned long long job_wall(void)
{
    // the nanoseconds of the calendar, at the step of its microseconds
    return platform_epoch_microseconds() * 1000ULL;
}

static unsigned char *job_file_read(const char *path, unsigned long long *length)
{
    *length = 0ULL;
    PlatformFile *const file = platform_file_open(path, "rb");
    if (file == EMBED_NULL)
    {
        return EMBED_NULL;
    }
    unsigned char *bytes = EMBED_NULL;
    const long size = (platform_file_seek(file, 0L, PLATFORM_FILE_FROM_END) == 0) ? platform_file_tell(file) : -1L;
    if ((size > 0L) && (platform_file_seek(file, 0L, PLATFORM_FILE_FROM_START) == 0))
    {
        // The bytes last past this call until the caller gives them back. No call below the caller holds that life:
        // the persistent tier
        bytes = (unsigned char *)platform_cell_taken((embed_word)size, platform_place_g_program_owner,
                                                     PLATFORM_TIER_PERSISTENT);
        if ((bytes != EMBED_NULL) && (platform_file_read_items(bytes, 1u, (embed_word)size, file) == (embed_word)size))
        {
            *length = (unsigned long long)size;
        }
    }
    platform_file_close(file);
    if (*length == 0ULL)
    {
        platform_cell_released(bytes, platform_place_g_program_owner);
        return EMBED_NULL;
    }
    return bytes;
}

static int job_ticket_sealed(const char *lost_path)
{
    // the ticket's last line is "seal " and 64 hex digits, and it seals every byte above it
    char path[ENGINE_PATH_CAPACITY];
    VerbaLinea formed_line_1 = mmgr_line_over(path, EMBED_SIZEOF(path));
    mmgr_line_put(&formed_line_1, lost_path);
#if defined(_WIN32)
    mmgr_line_put(&formed_line_1, "\\");
#else
    mmgr_line_put(&formed_line_1, "/");
#endif
    mmgr_line_put(&formed_line_1, "ticket");
    (void)mmgr_line_finish(&formed_line_1);
    const int named = (int)formed_line_1.at;
    unsigned long long length = 0ULL;
    // the test compares a non-negative length whole against the capacity
    unsigned char *const text =
        ((named > 0) && ((embed_word)named < EMBED_SIZEOF(path))) ? job_file_read(path, &length) : EMBED_NULL;
    const unsigned long long line = 5ULL + (2ULL * OBSIGNATIO_SIGNUM_BYTES) + 1ULL;
    int passed = (text != EMBED_NULL) && (length > line) &&
                 (EMBED_CALL(memor.cmp, MemoriaCfg, .src = text + (length - line), .other = "seal ", .bytes = 5u) == 0);
    const unsigned long long body = passed ? (length - line) : 0ULL;
    unsigned char signum[OBSIGNATIO_SIGNUM_BYTES];
    for (unsigned int byte = 0u; passed && (byte < OBSIGNATIO_SIGNUM_BYTES); byte += 1u)
    {
        unsigned int value = 0u;
        char pair[3] = {(char)text[body + 5u + (2u * byte)], (char)text[body + 6u + (2u * byte)], '\0'};
        PlatformFields scanned;
        passed = (platform_fields_text(&scanned, pair) && platform_field_hex(&scanned, &value, 2u));
        signum[byte] = (unsigned char)value;
    }
    const char note[] = "precalc saved\n";
    passed = passed && (body >= (EMBED_SIZEOF(note) - 1u)) &&
             (EMBED_CALL(memor.cmp, MemoriaCfg, .src = text + body - (EMBED_SIZEOF(note) - 1u), .other = note,
                         .bytes = EMBED_SIZEOF(note) - 1u) == 0);
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    const ObsignatioSealRequest seal = {text, body, signum, &error};
    passed = passed && (obsignatio_seal_verify(&seal) == 1L);
    platform_cell_released(text, platform_place_g_program_owner);
    return passed;
}

int program_main(int count, char **arguments)
{
    // every check here is of the device, which the words choose and the machine must have
    if (!platform_device_required(&count, arguments))
    {
        return 1;
    }
    if (count < 2)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  tessera job test: the daemon's own folder (its --state) is the one argument");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 2;
    }
    PlatformDeviceIdentity properties;
    if (!platform_device_identity_read(&properties))
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  tessera job test: the device gave no identity");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 1;
    }
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    TesseraJobSubmit submit;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &submit, .bytes = EMBED_SIZEOF(submit), .val = 0);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = submit.device, .src = properties.uuid, .bytes = TESSERA_DEVICE_BYTES);
    unsigned long long luid = 0ULL;
#if defined(_WIN32)
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &luid, .src = properties.luid, .bytes = EMBED_SIZEOF(luid));
#endif
    submit.luid = luid;
    // a signum of this run alone: the history contains nothing for it before its first job
    const unsigned long long made = job_wall();
    for (unsigned int at = 0u; at < ENGINE_SIGNUM_BYTES; at += 1u)
    {
        submit.signum.bytes[at] = (unsigned char)((made >> (8u * (at % 8u))) ^ (0xA5u + at));
    }
    submit.declared = JOB_TEST_DECLARED;
    submit.grace_microseconds = 400000ULL;
    submit.sweep_microseconds = 20000ULL;
    submit.error = &error;

    // 1: admitted on its declaration, then grows past it
    TesseraClient *client = EMBED_NULL;
    TesseraTicket ticket;
    long answer = tessera_job_submit(&submit, &client, &ticket);
    job_check((answer == 0L) && (ticket.over_budget == 0u) && (ticket.lost == 0u) &&
                  (ticket.granted == (ticket.located + JOB_TEST_DECLARED)),
              "a job never seen is admitted on its declaration over what its process occupied");
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  its process occupied ");
        mmgr_line_decimal(output_line, ticket.located, 1u);
        mmgr_line_put(output_line, " bytes as it requested");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    void *device_memory = EMBED_NULL;
    job_check(platform_device_room_taken(JOB_TEST_BYTES, platform_place_g_program_owner, 1, (void **)&device_memory),
              "the job takes device memory");
    job_check(platform_device_filled(device_memory, (unsigned char)(1), JOB_TEST_BYTES), "the job touches it");
    (void)platform_device_waited();
    job_sleep_milliseconds(400u);
    answer = (client != EMBED_NULL) ? tessera_job_release(client, &ticket, &error) : -1L;
    job_check(answer == 0L, "the job releases");
    // the process took its whole pool before the submit, and the daemon counts it as located. The take comes from
    // inside the pool. Thus the job does not grow past its declaration
    job_check(ticket.grown_to == 0ULL, "a take inside the pool that its process holds does not grow the job");
    job_check(ticket.last_peak >= JOB_TEST_BYTES, "its release reports the peak measured by its pid");
    const unsigned long long peak = ticket.last_peak;
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  declared ");
        mmgr_line_decimal(output_line, JOB_TEST_DECLARED, 1u);
        mmgr_line_put(output_line, ", grew to ");
        mmgr_line_decimal(output_line, ticket.grown_to, 1u);
        mmgr_line_put(output_line, ", peak ");
        mmgr_line_decimal(output_line, peak, 1u);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    // 2: over its signum's peak the daemon prompts it, and the override admits it. The process holds about its peak.
    // Thus a declaration of JOB_TEST_BYTES on top takes the whole need past the peak
    submit.declared = JOB_TEST_BYTES;
    answer = tessera_job_submit(&submit, &client, &ticket);
    job_check((answer == 0L) && (ticket.over_budget != 0u), "declaring more on top of the recorded peak is prompted");
    job_check((answer == 0L) && (ticket.last_peak == peak), "the prompt names the recorded peak");
    answer = (answer == 0L) ? tessera_job_override(client, &ticket, &error) : -1L;
    job_check((answer == 0L) && (ticket.over_budget == 0u) && (ticket.granted == (ticket.located + JOB_TEST_BYTES)),
              "the override admits it on its declaration over what its process occupied");
    job_check((answer == 0L) && (ticket.located >= JOB_TEST_BYTES),
              "the memory its process retained from the first job is measured as located");
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  located on the first job's memory: ");
        mmgr_line_decimal(output_line, ticket.located, 1u);
        mmgr_line_put(output_line, " bytes");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    answer = (answer == 0L) ? tessera_job_release(client, &ticket, &error) : -1L;
    job_check(answer == 0L, "the overridden job releases");

    // 3: a job that declares nothing on top is within its peak, and the daemon admits it at once. The daemon grants it
    // the larger of what its process holds and the recorded peak
    submit.declared = 0ULL;
    answer = tessera_job_submit(&submit, &client, &ticket);
    job_check((answer == 0L) && (ticket.over_budget == 0u) &&
                  (ticket.granted == ((ticket.last_peak > ticket.located) ? ticket.last_peak : ticket.located)),
              "declaring nothing on top of what its process holds is admitted at once");
    answer = (answer == 0L) ? tessera_job_release(client, &ticket, &error) : -1L;
    job_check(answer == 0L, "that job releases");

    // 4: over it with no answer, reserved past its grace time and lost, then released by the precalc saved
    submit.declared = JOB_TEST_BYTES;
    answer = tessera_job_submit(&submit, &client, &ticket);
    job_check((answer == 0L) && (ticket.over_budget != 0u), "over the peak again is prompted");
    answer = (answer == 0L) ? tessera_job_wait(client, &ticket, &error) : -1L;
    job_check((answer == 0L) && (ticket.lost != 0u) && (ticket.lost_path[0] != '\0'),
              "unanswered past its grace time, it is lost and its ticket names the lost and found place");
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  lost and found: ");
        mmgr_line_put(output_line, ticket.lost_path);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    answer = (answer == 0L) ? tessera_job_precalc_saved(client, &error) : -1L;
    job_check(answer == 0L, "the precalc saved in lost and found releases the job");
    // the daemon's ticket of the lost job is in the daemon's own folder, which the run gave it
    char daemon_lost[ENGINE_PATH_CAPACITY];
    const int daemon_named = tessera_path_lost(arguments[1], submit.device, ticket.identity, &submit.signum,
                                               daemon_lost, EMBED_SIZEOF(daemon_lost));
    job_check((answer == 0L) && daemon_named && job_ticket_sealed(daemon_lost),
              "the daemon's lost ticket is sealed with the precalc note in it");

    // 5: the daemon refuses at once a job that declares twice the device's memory. The override takes it past its
    // peak, and the device still has no room for it. The refusal gives the bytes that it needs and the device's room
    submit.declared = 2ULL * properties.memory_bytes;
    submit.override_budget = 1u;
    answer = tessera_job_submit(&submit, &client, &ticket);
    job_check((answer == TESSERA_ERROR) && (client == EMBED_NULL), "a job past the whole device is refused, not held");
    job_check((ticket.needed == submit.declared) && (ticket.room != 0ULL) && (ticket.room < ticket.needed),
              "the refusal gives the bytes that the job needs and the room that the device can give");
    job_check(ticket.waited < 5000000ULL, "the refusal comes at once");
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  refused: needs ");
        mmgr_line_decimal(output_line, ticket.needed, 1u);
        mmgr_line_put(output_line, ", the device can give ");
        mmgr_line_decimal(output_line, ticket.room, 1u);
        mmgr_line_put(output_line, ", after ");
        mmgr_line_decimal(output_line, ticket.waited, 1u);
        mmgr_line_put(output_line, " us");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    platform_device_given(device_memory, platform_place_g_program_owner);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  tessera job test: ");
        mmgr_line_decimal(output_line, s_job_checks, 1u);
        mmgr_line_put(output_line, " checks, ");
        mmgr_line_decimal(output_line, s_job_failed, 1u);
        mmgr_line_put(output_line, " failed");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return (s_job_failed == 0ULL) ? 0 : 1;
}
