// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
//
// tessera end to end: the client against the system's daemon, on this device. The run starts the daemon, and its own
// folder is the one argument here. No client starts a daemon.
//
// The daemon reserves each job its declaration over the bytes that its process already occupied as it requested. The
// daemon measures those bytes and reports them on admission. The test retains its first job's memory, and every later
// job's process is on it. A job that declares less than it then occupies gets its declaration, and the daemon tells it
// that it grew. The daemon records its peak under its signum.
//
// The daemon prompts a job of the same signum that declares four times that peak, and the override admits it. A job
// within the peak starts at once. A job over it again that gives no answer stays reserved past its grace time, and the
// daemon counts it lost. Its ticket names the lost and found place, a folder of the user's own. The precalc saved there
// releases it. The daemon seals its own ticket, in the daemon's folder, with the precalc note in it.
// tessera_history_test checks the history's seal, since a test cannot end the system's daemon.
#include "../../../../../../../includes/platform/platform.h"
#include "../../../../../../../src/cu/engine/runtime/daemon/tessera.h"
#include "../../../../../../../src/cu/engine/runtime/obsignatio/obsignatio.h"

#include "../../../../../../../includes/platform/platform_device.h"
#include "memoria_operor/memoria_operor.h"

#if defined(_WIN32)
#define NOMINMAX
#include <windows.h>
#else

#include "../../../../../../../includes/platform/posix/posix_kernel.h"
#endif

#define JOB_TEST_DECLARED (64ULL << 20u)
#define JOB_TEST_BYTES (256ULL << 20u)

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
    if (file == NULL)
    {
        return NULL;
    }
    unsigned char *bytes = NULL;
    const long size = (platform_file_seek(file, 0L, PLATFORM_FILE_FROM_END) == 0) ? platform_file_tell(file) : -1L;
    if ((size > 0L) && (platform_file_seek(file, 0L, PLATFORM_FILE_FROM_START) == 0))
    {
        bytes = (unsigned char *)platform_cell_taken((size_t)size, platform_place_g_program_owner, 0);
        if ((bytes != NULL) && (platform_file_read_items(bytes, 1u, (size_t)size, file) == (size_t)size))
        {
            *length = (unsigned long long)size;
        }
    }
    platform_file_close(file);
    if (*length == 0ULL)
    {
        platform_cell_released(bytes, platform_place_g_program_owner);
        return NULL;
    }
    return bytes;
}

static int job_ticket_sealed(const char *lost_path)
{
    // the ticket's last line is "seal " and 64 hex digits, sealing every byte above it
    char path[ENGINE_PATH_CAPACITY];
    VerbaLinea formed_line_1 = mmgr_line_over(path, sizeof(path));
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
    // a non-negative length is compared whole against the capacity
    unsigned char *const text = ((named > 0) && ((size_t)named < sizeof(path))) ? job_file_read(path, &length) : NULL;
    const unsigned long long line = 5ULL + (2ULL * OBSIGNATIO_SIGNUM_BYTES) + 1ULL;
    int passed = (text != NULL) && (length > line) &&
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
    passed = passed && (body >= (sizeof(note) - 1u)) &&
             (EMBED_CALL(memor.cmp, MemoriaCfg, .src = text + body - (sizeof(note) - 1u), .other = note,
                         .bytes = sizeof(note) - 1u) == 0);
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = sizeof(error), .val = 0);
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
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = sizeof(error), .val = 0);
    TesseraJobSubmit submit;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &submit, .bytes = sizeof(submit), .val = 0);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = submit.device, .src = properties.uuid, .bytes = TESSERA_DEVICE_BYTES);
    unsigned long long luid = 0ULL;
#if defined(_WIN32)
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &luid, .src = properties.luid, .bytes = sizeof(luid));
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
    TesseraClient *client = NULL;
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
    void *device_memory = NULL;
    job_check(platform_device_room_taken(JOB_TEST_BYTES, platform_place_g_program_owner, 1, (void **)&device_memory),
              "the job takes device memory");
    job_check(platform_device_filled(device_memory, (unsigned char)(1), JOB_TEST_BYTES), "the job touches it");
    (void)platform_device_waited();
    job_sleep_milliseconds(400u);
    answer = (client != NULL) ? tessera_job_release(client, &ticket, &error) : -1L;
    job_check(answer == 0L, "the job releases");
    job_check(ticket.grown_to >= JOB_TEST_BYTES, "a job occupying more than it declared is informed it grew");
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

    // 2: over its signum's peak it is prompted, and the override admits it
    submit.declared = 4ULL * peak;
    answer = tessera_job_submit(&submit, &client, &ticket);
    job_check((answer == 0L) && (ticket.over_budget != 0u), "declaring four times the recorded peak is prompted");
    job_check((answer == 0L) && (ticket.last_peak == peak), "the prompt names the recorded peak");
    answer = (answer == 0L) ? tessera_job_override(client, &ticket, &error) : -1L;
    job_check((answer == 0L) && (ticket.over_budget == 0u) && (ticket.granted == (ticket.located + (4ULL * peak))),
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

    // 3: within its peak it is admitted at once
    submit.declared = peak;
    answer = tessera_job_submit(&submit, &client, &ticket);
    job_check((answer == 0L) && (ticket.over_budget == 0u) && (ticket.granted == (ticket.located + peak)),
              "declaring the recorded peak is admitted, over what its process occupied");
    answer = (answer == 0L) ? tessera_job_release(client, &ticket, &error) : -1L;
    job_check(answer == 0L, "that job releases");

    // 4: over it with no answer, reserved past its grace time and lost, then released by the precalc saved
    submit.declared = 4ULL * peak;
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
                                               daemon_lost, sizeof(daemon_lost));
    job_check((answer == 0L) && daemon_named && job_ticket_sealed(daemon_lost),
              "the daemon's lost ticket is sealed with the precalc note in it");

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
