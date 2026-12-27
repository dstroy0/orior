// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// obsignatio_job_test.cu: the test compares the seal of the lanes as one job of the device (obsignatio_lanes_job)
// with obsignatio_lanes, node for node. The rows go below one chunk and across several chunks. It compares the seal of
// a stream of bits as one job (obsignatio_bits_job) with obsignatio_bits, signum for signum. It compares the seals of
// the host (obsignatio_lanes_host, obsignatio_bits_host) with the jobs in the same cases. An offset past the stream
// must give an error in all three
#include "../../../../../includes/codecs/obsignatio/obsignatio.h"
#include "../../../../../includes/platform/platform.h"

#include "../../../../../includes/platform/platform_device.h"
#include "memoria_operor/memoria_operor.h"

// the most lanes of a case, the most nodes of its seal, and the words and messages of the stream
#define JOB_TEST_LANES_MAX (2u * 4u * 9u * 1500u)
#define JOB_TEST_NODES_MAX (2u * 4u * 9u + 2u * 4u + 2u + 1u)
#define JOB_TEST_LIMBS 4096u
#define JOB_TEST_MESSAGES 37u

// the seeded words that each case draws its bytes from
static unsigned int s_seed = 0x85EBCA6Bu;

static unsigned int job_test_drawn(void)
{
    s_seed ^= s_seed << 13u;
    s_seed ^= s_seed >> 17u;
    s_seed ^= s_seed << 5u;
    return s_seed;
}

// one check, printed as it passes or fails
static unsigned int job_test_check(int held, const char *what)
{
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, (held != 0) ? "  ok   " : "  FAIL ");
    mmgr_line_put(output_line, what);
    mmgr_line_ch(output_line, '\n');
    platform_line_out_ended();
    return (held != 0) ? 0u : 1u;
}

// The step of a direct seal that did not hold, with the type, the module and the site of its engine error
static void job_test_step_failed(const char *step, const EngineError *error)
{
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "       ");
    mmgr_line_put(output_line, step);
    mmgr_line_put(output_line, " did not hold: error type ");
    mmgr_line_decimal(output_line, (unsigned long long)error->type, 1u);
    mmgr_line_put(output_line, ", module ");
    mmgr_line_decimal(output_line, (unsigned long long)error->module, 1u);
    mmgr_line_put(output_line, ", site ");
    mmgr_line_decimal(output_line, error->site, 1u);
    mmgr_line_put(output_line, ", status ");
    mmgr_line_decimal_signed(output_line, error->status);
    mmgr_line_ch(output_line, '\n');
    platform_line_out_ended();
}

#if defined(__CUDACC__)
// the nodes of the lanes sealed by obsignatio_lanes from the memory of the device, copied back into `nodes`
static long job_test_lanes(const unsigned short *lanes, const unsigned long long extent[4], unsigned char *nodes)
{
    const unsigned long long count = extent[0] * extent[1] * extent[2] * extent[3];
    const unsigned long long bytes = obsignatio_lanes_nodes(extent) * OBSIGNATIO_SIGNUM_BYTES;
    void *device_lanes = EMBED_NULL;
    void *device_nodes = EMBED_NULL;
    long answer = -1L;
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    const int roomed =
        (platform_device_room_taken((embed_word)count * EMBED_SIZEOF(unsigned short), platform_place_g_program_owner, 1,
                                    (void **)&device_lanes)) &&
        (platform_device_room_taken((embed_word)bytes, platform_place_g_program_owner, 1, (void **)&device_nodes));
    const int crossed =
        roomed && platform_device_crossed_into(device_lanes, lanes, (embed_word)count * EMBED_SIZEOF(unsigned short));
    if (crossed)
    {
        // Explicit casts read the memory of the device as the lanes and the room of the nodes
        const ObsignatioLanesRequest request = {(const unsigned short *)device_lanes, extent,
                                                (unsigned char *)device_nodes, &error};
        answer = obsignatio_lanes(&request);
        if (answer != 0L)
        {
            job_test_step_failed("obsignatio_lanes", &error);
        }
        if ((answer == 0L) && (!platform_device_crossed_out(nodes, device_nodes, (embed_word)bytes)))
        {
            job_test_step_failed("the crossing out of the nodes", &error);
            answer = -1L;
        }
    }
    else
    {
        job_test_step_failed(roomed ? "the crossing into the lanes" : "the rooms of the lanes and the nodes", &error);
    }
    platform_device_given(device_nodes, platform_place_g_program_owner);
    platform_device_given(device_lanes, platform_place_g_program_owner);
    return answer;
}
#endif

// the nodes of the lanes sealed by obsignatio_lanes_job into `nodes`
static long job_test_lanes_job(const unsigned short *lanes, const unsigned long long extent[4], unsigned char *nodes)
{
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    const ObsignatioLanesJobRequest request = {lanes, extent, nodes, &error};
    return obsignatio_lanes_job(&request);
}

// the nodes of the lanes sealed on the host by obsignatio_lanes_host into `nodes`
static long job_test_lanes_host(const unsigned short *lanes, const unsigned long long extent[4], unsigned char *nodes)
{
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    const ObsignatioLanesJobRequest request = {lanes, extent, nodes, &error};
    return obsignatio_lanes_host(&request);
}

// One case of the lanes on the host: the nodes of the host and of the job compared byte for byte
static unsigned int job_test_lanes_host_case(const char *what, const unsigned short *lanes,
                                             const unsigned long long extent[4], unsigned char *nodes,
                                             unsigned char *nodes_job)
{
    const unsigned long long bytes = obsignatio_lanes_nodes(extent) * OBSIGNATIO_SIGNUM_BYTES;
    const int agree =
        (job_test_lanes_host(lanes, extent, nodes) == 0L) && (job_test_lanes_job(lanes, extent, nodes_job) == 0L) &&
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = nodes, .other = nodes_job, .bytes = (embed_word)bytes) == 0);
    return job_test_check(agree, what);
}

#if defined(__CUDACC__)
// One case of the lanes: the nodes sealed both ways and compared byte for byte
static unsigned int job_test_lanes_case(const char *what, const unsigned short *lanes,
                                        const unsigned long long extent[4], unsigned char *nodes,
                                        unsigned char *nodes_job)
{
    const unsigned long long bytes = obsignatio_lanes_nodes(extent) * OBSIGNATIO_SIGNUM_BYTES;
    const int agree =
        (job_test_lanes(lanes, extent, nodes) == 0L) && (job_test_lanes_job(lanes, extent, nodes_job) == 0L) &&
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = nodes, .other = nodes_job, .bytes = (embed_word)bytes) == 0);
    return job_test_check(agree, what);
}
#else
// A program with no runtime of the device has no direct seal. Its direct seals of the lanes and of the stream give the
// resource error of obsignatio, as the stubs of obsignatio_seal.cu give it
static unsigned int job_test_device_errored(void)
{
    unsigned char bytes[OBSIGNATIO_SIGNUM_BYTES] = {0};
    unsigned char signa[OBSIGNATIO_SIGNUM_BYTES];
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    const ObsignatioManyRequest many = {bytes, 1ULL, 1ULL, 1ULL, EMBED_NULL, OBSIGNATIO_MODE_HASH, signa, &error};
    const int many_errored = (obsignatio_many(&many) == OBSIGNATIO_ERROR) && (error.type == ENGINE_ERROR_RESOURCE) &&
                             (error.module == ENGINE_MODULE_OBSIGNATIO);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    const unsigned long long offsets[2] = {0ULL, 0ULL};
    const ObsignatioBitsRequest bits = {EMBED_NULL,           offsets, 1ULL,  0ULL, EMBED_NULL,
                                        OBSIGNATIO_MODE_HASH, signa,   &error};
    const int bits_errored = (obsignatio_bits(&bits) == OBSIGNATIO_ERROR) && (error.type == ENGINE_ERROR_RESOURCE) &&
                             (error.module == ENGINE_MODULE_OBSIGNATIO);
    return job_test_check(many_errored && bits_errored,
                          "the direct seals give the resource error where the program has no runtime of the device");
}
#endif

// the signa of the stream sealed by obsignatio_bits from the memory of the device, copied back into `signa`
static long job_test_bits(const unsigned int *limbs, const unsigned long long *offsets, unsigned long long bits,
                          const unsigned char *key, unsigned char *signa)
{
    void *device_limbs = EMBED_NULL;
    void *device_offsets = EMBED_NULL;
    void *device_signa = EMBED_NULL;
    long answer = -1L;
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    const int roomed = (platform_device_room_taken((JOB_TEST_LIMBS + 1u) * EMBED_SIZEOF(unsigned int),
                                                   platform_place_g_program_owner, 1, (void **)&device_limbs)) &&
                       (platform_device_room_taken(JOB_TEST_MESSAGES * EMBED_SIZEOF(unsigned long long),
                                                   platform_place_g_program_owner, 1, (void **)&device_offsets)) &&
                       (platform_device_room_taken(JOB_TEST_MESSAGES * OBSIGNATIO_SIGNUM_BYTES,
                                                   platform_place_g_program_owner, 1, (void **)&device_signa));
    const int crossed =
        roomed &&
        (platform_device_filled(device_limbs, (unsigned char)(0),
                                (JOB_TEST_LIMBS + 1u) * EMBED_SIZEOF(unsigned int))) &&
        (platform_device_crossed_into(device_limbs, limbs, JOB_TEST_LIMBS * EMBED_SIZEOF(unsigned int))) &&
        (platform_device_crossed_into(device_offsets, offsets, JOB_TEST_MESSAGES * EMBED_SIZEOF(unsigned long long)));
    if (crossed == 0)
    {
        job_test_step_failed(roomed ? "the crossing into the stream and the offsets"
                                    : "the rooms of the stream, the offsets and the signa",
                             &error);
    }
    if (crossed)
    {
        // Explicit casts read the memory of the device as the stream, the offsets and the room of the signa
        const ObsignatioBitsRequest request = {(const unsigned int *)device_limbs,
                                               (const unsigned long long *)device_offsets,
                                               JOB_TEST_MESSAGES,
                                               bits,
                                               key,
                                               OBSIGNATIO_MODE_KEYED,
                                               (unsigned char *)device_signa,
                                               &error};
        answer = obsignatio_bits(&request);
        if ((answer == 0L) &&
            (!platform_device_crossed_out(signa, device_signa, JOB_TEST_MESSAGES * OBSIGNATIO_SIGNUM_BYTES)))
        {
            job_test_step_failed("the crossing out of the signa", &error);
            answer = -1L;
        }
    }
    platform_device_given(device_signa, platform_place_g_program_owner);
    platform_device_given(device_offsets, platform_place_g_program_owner);
    platform_device_given(device_limbs, platform_place_g_program_owner);
    return answer;
}

// the signa of the stream sealed by obsignatio_bits_job into `signa`
static long job_test_bits_job(const unsigned int *limbs, const unsigned long long *offsets, unsigned long long bits,
                              const unsigned char *key, unsigned char *signa)
{
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    const ObsignatioBitsJobRequest request = {limbs, offsets, JOB_TEST_MESSAGES, bits, key, OBSIGNATIO_MODE_KEYED,
                                              signa, &error};
    return obsignatio_bits_job(&request);
}

// the signa of the stream sealed on the host by obsignatio_bits_host into `signa`
static long job_test_bits_host(const unsigned int *limbs, const unsigned long long *offsets, unsigned long long bits,
                               const unsigned char *key, unsigned char *signa)
{
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    const ObsignatioBitsJobRequest request = {limbs, offsets, JOB_TEST_MESSAGES, bits, key, OBSIGNATIO_MODE_KEYED,
                                              signa, &error};
    return obsignatio_bits_host(&request);
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    const unsigned int place = platform_place_g_program_owner;
    unsigned short *const lanes = (unsigned short *)platform_cell_taken(
        JOB_TEST_LANES_MAX * EMBED_SIZEOF(unsigned short), place, PLATFORM_TIER_TEMPORARY);
    unsigned char *const nodes = (unsigned char *)platform_cell_taken(JOB_TEST_NODES_MAX * OBSIGNATIO_SIGNUM_BYTES,
                                                                      place, PLATFORM_TIER_TEMPORARY);
    unsigned char *const nodes_job = (unsigned char *)platform_cell_taken(JOB_TEST_NODES_MAX * OBSIGNATIO_SIGNUM_BYTES,
                                                                          place, PLATFORM_TIER_TEMPORARY);
    unsigned int *const limbs = (unsigned int *)platform_cell_taken(JOB_TEST_LIMBS * EMBED_SIZEOF(unsigned int), place,
                                                                    PLATFORM_TIER_TEMPORARY);
    unsigned char *const signa = (unsigned char *)platform_cell_taken(JOB_TEST_MESSAGES * OBSIGNATIO_SIGNUM_BYTES,
                                                                      place, PLATFORM_TIER_TEMPORARY);
    unsigned char *const signa_job = (unsigned char *)platform_cell_taken(JOB_TEST_MESSAGES * OBSIGNATIO_SIGNUM_BYTES,
                                                                          place, PLATFORM_TIER_TEMPORARY);
    if ((lanes == EMBED_NULL) || (nodes == EMBED_NULL) || (nodes_job == EMBED_NULL) || (limbs == EMBED_NULL) ||
        (signa == EMBED_NULL) || (signa_job == EMBED_NULL))
    {
        return 1;
    }
    for (unsigned int at = 0u; at < JOB_TEST_LANES_MAX; at++)
    {
        // Explicit cast keeps the low 16 bits of the drawn word as a sample
        lanes[at] = (unsigned short)(job_test_drawn() & 0xFFFFu);
    }
    for (unsigned int at = 0u; at < JOB_TEST_LIMBS; at++)
    {
        limbs[at] = job_test_drawn();
    }
    // The offsets rise by a drawn step of below 3000 bits. 37 messages end below the 131072 bits of the stream
    unsigned long long offsets[JOB_TEST_MESSAGES];
    unsigned long long at_bit = 0ULL;
    for (unsigned int message = 0u; message < JOB_TEST_MESSAGES; message++)
    {
        offsets[message] = at_bit;
        at_bit += job_test_drawn() % 3000u;
    }
    const unsigned long long bits = at_bit;
    unsigned char key[OBSIGNATIO_KEY_BYTES];
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    if (obsignatio_level_key(OBSIGNATIO_LEVEL_CHUNK, key, &error) != 0L)
    {
        return 1;
    }

    const unsigned long long short_rows[4] = {1ULL, 3ULL, 5ULL, 300ULL};
    const unsigned long long long_rows[4] = {2ULL, 4ULL, 9ULL, 1500ULL};
    unsigned int failed = 0u;
#if defined(__CUDACC__)
    const char *const checks = "  obsignatio job test: 7 checks, ";
    failed += job_test_lanes_case("rows below one chunk seal as obsignatio_lanes seals them", lanes, short_rows, nodes,
                                  nodes_job);
    failed += job_test_lanes_case("rows of three chunks seal as obsignatio_lanes seals them", lanes, long_rows, nodes,
                                  nodes_job);
    failed += job_test_check((job_test_bits(limbs, offsets, bits, key, signa) == 0L) &&
                                 (job_test_bits_job(limbs, offsets, bits, key, signa_job) == 0L) &&
                                 (EMBED_CALL(memor.cmp, MemoriaCfg, .src = signa, .other = signa_job,
                                             .bytes = JOB_TEST_MESSAGES * OBSIGNATIO_SIGNUM_BYTES) == 0),
                             "the messages of a stream seal as obsignatio_bits seals them");
#else
    const char *const checks = "  obsignatio job test: 5 checks, ";
    failed += job_test_device_errored();
#endif
    failed += job_test_lanes_host_case("rows below one chunk seal on the host as the job seals them", lanes, short_rows,
                                       nodes, nodes_job);
    failed += job_test_lanes_host_case("rows of three chunks seal on the host as the job seals them", lanes, long_rows,
                                       nodes, nodes_job);
    failed += job_test_check((job_test_bits_host(limbs, offsets, bits, key, signa) == 0L) &&
                                 (job_test_bits_job(limbs, offsets, bits, key, signa_job) == 0L) &&
                                 (EMBED_CALL(memor.cmp, MemoriaCfg, .src = signa, .other = signa_job,
                                             .bytes = JOB_TEST_MESSAGES * OBSIGNATIO_SIGNUM_BYTES) == 0),
                             "the messages of a stream seal on the host as the job seals them");
    offsets[20] = bits + 1ULL;
    failed += job_test_check((job_test_bits(limbs, offsets, bits, key, signa) != 0L) &&
                                 (job_test_bits_job(limbs, offsets, bits, key, signa_job) != 0L) &&
                                 (job_test_bits_host(limbs, offsets, bits, key, signa) != 0L),
                             "an offset past the stream errors on the device, in the job and on the host");

    platform_cell_released(signa_job, place);
    platform_cell_released(signa, place);
    platform_cell_released(limbs, place);
    platform_cell_released(nodes_job, place);
    platform_cell_released(nodes, place);
    platform_cell_released(lanes, place);
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, checks);
    mmgr_line_decimal(output_line, failed, 1u);
    mmgr_line_put(output_line, " failed\n");
    platform_line_out_ended();
    return (failed == 0u) ? 0 : 1;
}
