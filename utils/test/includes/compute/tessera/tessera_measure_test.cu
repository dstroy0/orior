// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#include "../../../../../includes/compute/tessera/tessera.h"
#include "../../../../../includes/compute/tessera/tessera_measure.h"
#include "../../../../../includes/platform/platform.h"

#include "../../../../../includes/platform/platform_device.h"
#include "memoria_operor/memoria_operor.h"

#if defined(_WIN32)
#define NOMINMAX
#include <windows.h>
#else
#include "../../../../../includes/platform/posix/posix_kernel.h"
#endif

#define MEASURE_TEST_BYTES (256ULL << 20u)

// The pool of the device that the test defines, twice the default. The test takes one cell of the whole default, and
// the pool's own records need room beside that cell
static const unsigned long long s_device_pool_bytes = 2ULL * PLATFORM_DEVICE_POOL_BYTES;

extern "C" unsigned long long device_pool_bytes(void)
{
    return s_device_pool_bytes;
}

static unsigned long long measure_test_self(void)
{
#if defined(_WIN32)
    return GetCurrentProcessId();
#else
    // a pid is positive, which fits in an unsigned long long
    return (unsigned long long)kernel_getpid();
#endif
}

static int measure_test_child_ends(unsigned long long *failed)
{
#if defined(_WIN32)
    STARTUPINFOA startup;
    PROCESS_INFORMATION child;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &startup, .bytes = EMBED_SIZEOF(startup), .val = 0);
    startup.cb = EMBED_SIZEOF(startup);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &child, .bytes = EMBED_SIZEOF(child), .val = 0);
    char command[] = "cmd.exe /c exit 0";
    if (!CreateProcessA(EMBED_NULL, command, EMBED_NULL, EMBED_NULL, FALSE, CREATE_SUSPENDED | CREATE_NO_WINDOW,
                        EMBED_NULL, EMBED_NULL, &startup, &child))
    {
        *failed += 1ULL;
        return 1;
    }
    TesseraProcess *const process = tessera_process_open(child.dwProcessId);
    const int lived = (process != EMBED_NULL) && tessera_process_lives(process);
    ResumeThread(child.hThread);
    WaitForSingleObject(child.hProcess, INFINITE);
    const int ended = (process != EMBED_NULL) && !tessera_process_lives(process);
    tessera_process_release(process);
    CloseHandle(child.hThread);
    CloseHandle(child.hProcess);
#else
    int ready[2];
    if (kernel_pipe2(ready, 0) != 0)
    {
        *failed += 1ULL;
        return 1;
    }
    const kernel_pid child = kernel_fork();
    if (child == 0)
    {
        char wait_byte = 0;
        kernel_close(ready[1]);
        const kernel_ssize read_bytes = kernel_read(ready[0], &wait_byte, 1u);
        kernel_exit((read_bytes >= 0) ? 0 : 1);
    }
    kernel_close(ready[0]);
    // a pid is positive, which fits in an unsigned long long
    TesseraProcess *const process = tessera_process_open((unsigned long long)child);
    const int lived = (process != EMBED_NULL) && tessera_process_lives(process);
    kernel_close(ready[1]);
    int status = 0;
    kernel_waitpid(child, &status, 0);
    const int ended = (process != EMBED_NULL) && !tessera_process_lives(process);
    tessera_process_release(process);
#endif
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  a child opened: lived ");
        mmgr_line_decimal_signed(output_line, lived);
        mmgr_line_put(output_line, ", then ended ");
        mmgr_line_decimal_signed(output_line, ended);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    *failed += lived ? 0ULL : 1ULL;
    *failed += ended ? 0ULL : 1ULL;
    return 2;
}

int program_main(int word_count, char **words)
{
    // every check here is of the device, which the words choose and the machine must have
    if (!platform_device_required(&word_count, words))
    {
        return 1;
    }
    unsigned long long failed = 0ULL;
    unsigned long long cases = 0ULL;
    PlatformDeviceIdentity properties;
    if (!platform_device_identity_read(&properties))
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  no device answered; the measure test needs one");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 1;
    }
    unsigned char device[TESSERA_DEVICE_BYTES];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = device, .src = properties.uuid, .bytes = TESSERA_DEVICE_BYTES);
    unsigned long long luid = 0ULL;
#if defined(_WIN32)
    LUID adapter;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &adapter, .src = properties.luid, .bytes = EMBED_SIZEOF(adapter));
    // the high part is a signed long whose bits form the upper word of the luid
    luid = ((unsigned long long)(unsigned long)adapter.HighPart << 32u) | adapter.LowPart;
#endif
    TesseraMeasure *const measure = tessera_measure_open(device, luid);
    failed += (measure != EMBED_NULL) ? 0ULL : 1ULL;
    cases += 1ULL;
    if (measure == EMBED_NULL)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  the measure did not open\n  tessera measure: ");
            mmgr_line_decimal(output_line, failed, 1u);
            mmgr_line_put(output_line, " failed");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 1;
    }
    unsigned long long capacity = 0ULL;
    unsigned long long in_use_before = 0ULL;
    const int read_device = tessera_measure_device(measure, &capacity, &in_use_before);
    failed += (read_device && (capacity >= properties.memory_bytes) && (in_use_before <= capacity)) ? 0ULL : 1ULL;
    cases += 1ULL;
    // under WSL the daemon reads no pid from outside: this process reads itself, as a job's client does there
    const int reported = tessera_measure_reported(measure) && tessera_self_paravirtual();
    failed += (tessera_measure_reported(measure) == tessera_self_paravirtual()) ? 0ULL : 1ULL;
    cases += 1ULL;
    unsigned long long used_before = 0ULL;
    const int read_before = reported ? tessera_self_measure(luid, &used_before)
                                     : tessera_measure_process(measure, measure_test_self(), &used_before);
    void *block = EMBED_NULL;
    const int allocated =
        platform_device_room_taken(MEASURE_TEST_BYTES, platform_place_g_program_owner, 1, (void **)&block);
    const int touched = allocated && (platform_device_filled(block, (unsigned char)(0x5A), MEASURE_TEST_BYTES)) &&
                        (platform_device_waited());
    unsigned long long used_after = 0ULL;
    const int read_after = reported ? tessera_self_measure(luid, &used_after)
                                    : tessera_measure_process(measure, measure_test_self(), &used_after);
    unsigned long long in_use_after = 0ULL;
    const int read_device_after = tessera_measure_device(measure, &capacity, &in_use_after);
    // The process takes its whole pool one time, before the first read. The measure reads that pool in the process's
    // bytes. A take comes from inside the pool. Thus the bytes of the process do not grow by the take
    failed += (read_before && read_after && touched && (used_before >= s_device_pool_bytes) &&
               (used_after < used_before + MEASURE_TEST_BYTES))
                  ? 0ULL
                  : 1ULL;
    cases += 1ULL;
    // the use of the device includes the pool that this process holds
    failed += (read_device_after && (in_use_before >= used_before)) ? 0ULL : 1ULL;
    cases += 1ULL;
    unsigned long long used_other = 0ULL;
    const int read_other = tessera_measure_process(measure, 0xFFFFFFF0ULL, &used_other);
    // a pid with no device work reads 0; under WSL the daemon reads no pid from outside at all
    failed += ((reported ? !read_other : read_other) && (used_other == 0ULL)) ? 0ULL : 1ULL;
    cases += 1ULL;
    // the runtime's byte count is an embed_word, which fits in an unsigned long long
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  device ");
        mmgr_line_decimal(output_line, capacity, 1u);
        mmgr_line_put(output_line, " bytes (the runtime reports ");
        mmgr_line_decimal(output_line, (unsigned long long)properties.memory_bytes, 1u);
        mmgr_line_put(output_line, "), in use ");
        mmgr_line_decimal(output_line, in_use_before, 1u);
        mmgr_line_put(output_line, " then ");
        mmgr_line_decimal(output_line, in_use_after, 1u);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  this process ");
        mmgr_line_decimal(output_line, used_before, 1u);
        mmgr_line_put(output_line, " bytes, then ");
        mmgr_line_decimal(output_line, used_after, 1u);
        mmgr_line_put(output_line, " after ");
        mmgr_line_decimal(output_line, MEASURE_TEST_BYTES, 1u);
        mmgr_line_put(output_line, " allocated (");
        mmgr_line_put(output_line, reported ? "read by itself: WSL reports each process's own bytes" : "read by pid");
        mmgr_line_put(output_line, ")");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    platform_device_given(block, platform_place_g_program_owner);
    TesseraProcess *const self = tessera_process_open(measure_test_self());
    failed += ((self != EMBED_NULL) && tessera_process_lives(self)) ? 0ULL : 1ULL;
    cases += 1ULL;
    tessera_process_release(self);
    // the count of cases is two, widened
    cases += (unsigned long long)measure_test_child_ends(&failed);
    tessera_measure_close(measure);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  tessera measure: ");
        mmgr_line_decimal(output_line, cases, 1u);
        mmgr_line_put(output_line, " cases, ");
        mmgr_line_decimal(output_line, failed, 1u);
        mmgr_line_put(output_line, " failed");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return (failed == 0ULL) ? 0 : 1;
}
