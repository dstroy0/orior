// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// floor_match_main.cu: main
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/platform/platform_device.h"
#include "floor_match_internal.h"
#include "memoria_operor/memoria_operor.h"

int program_main(int count, char **arguments)
{
    // a sim of the device runs on the device alone. On a machine with none it says so and runs no check
    if (!platform_device_required(&count, arguments))
    {
        return 1;
    }
    char line_buffer[SIM_LINE_CAPACITY];
    SimResults results;
    sim_open(&results, line_buffer);
    unsigned short *const lanes = (unsigned short *)platform_cell_taken(
        (unsigned long long)((embed_word)MATCH_SAMPLES * EMBED_SIZEOF(unsigned short)),
        (unsigned int)platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    int *const crystal =
        (int *)platform_cell_taken((unsigned long long)((embed_word)MATCH_SAMPLES * EMBED_SIZEOF(int)),
                                   (unsigned int)platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    int *const corner =
        (int *)platform_cell_taken((unsigned long long)((embed_word)MATCH_FLOOR_VALUES * EMBED_SIZEOF(int)),
                                   (unsigned int)platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned short *const floor_values = (unsigned short *)platform_cell_taken(
        (unsigned long long)((embed_word)MATCH_FLOOR_VALUES * EMBED_SIZEOF(unsigned short)),
        (unsigned int)platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    long long *const work =
        (long long *)platform_cell_taken((unsigned long long)((embed_word)MATCH_SAMPLES * EMBED_SIZEOF(long long)),
                                         (unsigned int)platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    long long *const before =
        (long long *)platform_cell_taken((unsigned long long)((embed_word)MATCH_SAMPLES * EMBED_SIZEOF(long long)),
                                         (unsigned int)platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    long long *const floor_host =
        (long long *)platform_cell_taken((unsigned long long)((embed_word)MATCH_FLOOR_VALUES * EMBED_SIZEOF(long long)),
                                         (unsigned int)platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const planes = (unsigned int *)platform_cell_taken(
        (unsigned long long)((embed_word)(MATCH_BITS * MATCH_WORDS) * EMBED_SIZEOF(unsigned int)),
        (unsigned int)platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const queries = (unsigned int *)platform_cell_taken(
        (unsigned long long)((embed_word)MATCH_QUERIES * EMBED_SIZEOF(unsigned int)),
        (unsigned int)platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const matches = (unsigned int *)platform_cell_taken(
        (unsigned long long)((embed_word)MATCH_QUERIES * MATCH_WORDS * EMBED_SIZEOF(unsigned int)),
        (unsigned int)platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned char *const reads = (unsigned char *)platform_cell_taken(
        (unsigned long long)((embed_word)MATCH_QUERIES * MATCH_WORDS * EMBED_SIZEOF(unsigned char)),
        (unsigned int)platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned char *const present = (unsigned char *)platform_cell_cleared(
        (unsigned long long)((embed_word)MATCH_VALUES_MAX), (unsigned long long)(EMBED_SIZEOF(unsigned char)),
        (unsigned int)platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const expected =
        (unsigned int *)platform_cell_taken((unsigned long long)((embed_word)MATCH_WORDS * EMBED_SIZEOF(unsigned int)),
                                            (unsigned int)platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    int ok = (lanes != EMBED_NULL) && (crystal != EMBED_NULL) && (corner != EMBED_NULL) &&
             (floor_values != EMBED_NULL) && (work != EMBED_NULL) && (before != EMBED_NULL) &&
             (floor_host != EMBED_NULL) && (planes != EMBED_NULL) && (queries != EMBED_NULL) &&
             (matches != EMBED_NULL) && (reads != EMBED_NULL) && (present != EMBED_NULL) && (expected != EMBED_NULL);
    sim_check(&results, ok, "the host buffers are allocated");

    SimScene scene;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &scene, .bytes = EMBED_SIZEOF(scene), .val = 0);
    scene.frames = 1ULL;
    scene.extent[0] = MATCH_SIDE;
    scene.extent[1] = MATCH_SIDE;
    scene.extent[2] = MATCH_SIDE;
    scene.background = 200ULL;
    scene.ramp = 1ULL;
    scene.bodies = MATCH_FOUNDERS;
    SimBody body[MATCH_FOUNDERS];
    SimCamera camera;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &camera, .bytes = EMBED_SIZEOF(camera), .val = 0);
    camera.key = MATCH_KEY;
    camera.offset = 100ULL;
    camera.gain = 1ULL;
    camera.read_square = 3ULL;
    camera.pattern_range = 8ULL;
    camera.shot = 1ULL;
    SimDraws draws;
    draws.key = MATCH_KEY ^ MATCH_FOUNDER_PURPOSE;
    draws.counter = 0ULL;
    sim_founders_draw(&draws, &scene, body, MATCH_FOUNDERS);
    scene.body = body;
    // The frame's lanes stay to the end. Beside them goes the render, or the tower's pool for the frame with the floor,
    // the planes, the queries, the matches and the reads
    const unsigned long long render = sim_render_bytes(&scene, 0);
    const unsigned long long matched = tower_reserve_bytes(MATCH_SAMPLES) +
                                       platform_cell_bytes(MATCH_FLOOR_VALUES * EMBED_SIZEOF(unsigned short)) +
                                       platform_cell_bytes(MATCH_BITS * MATCH_WORDS * EMBED_SIZEOF(unsigned int)) +
                                       platform_cell_bytes(MATCH_QUERIES * EMBED_SIZEOF(unsigned int)) +
                                       platform_cell_bytes(MATCH_QUERIES * MATCH_WORDS * EMBED_SIZEOF(unsigned int)) +
                                       platform_cell_bytes(MATCH_QUERIES * MATCH_WORDS * EMBED_SIZEOF(unsigned char));
    ok = ok && sim_job_submit(&results, "floor_match", count, arguments,
                              platform_cell_bytes(MATCH_SAMPLES * EMBED_SIZEOF(unsigned short)) +
                                  ((render > matched) ? render : matched));

    unsigned short *device_lanes = EMBED_NULL;
    unsigned short *device_floor = EMBED_NULL;
    unsigned int *device_planes = EMBED_NULL;
    unsigned int *device_queries = EMBED_NULL;
    unsigned int *device_matches = EMBED_NULL;
    unsigned char *device_reads = EMBED_NULL;
    ok = ok && sim_status_check(&results,
                                !platform_device_room_taken((embed_word)MATCH_SAMPLES * EMBED_SIZEOF(unsigned short),
                                                            platform_place_g_program_owner, 1, (void **)&device_lanes),
                                "device frame");
    unsigned long long clipped = 0ULL;
    ok = ok && sim_render(&results, &scene, &camera, device_lanes, EMBED_NULL, EMBED_NULL, &clipped);
    sim_check(&results, ok && (clipped == 0ULL), "the frame renders with nothing clipped");
    ok = ok && (clipped == 0ULL) &&
         sim_status_check(&results,
                          !platform_device_crossed_out(lanes, device_lanes,
                                                       (embed_word)MATCH_SAMPLES * EMBED_SIZEOF(unsigned short)),
                          "frame read");

    // floor 2 from the engine, checked against the host's own lifting at every coefficient
    ok = ok && match_floor_engine(&results, device_lanes, crystal, corner, floor_values);
    unsigned long long equal = 0ULL;
    if (ok)
    {
        match_floor_host(lanes, work, before, floor_host);
        for (unsigned long long at = 0ULL; at < MATCH_FLOOR_VALUES; at += 1ULL)
        {
            equal += (floor_host[at] == (long long)floor_values[at]) ? 1ULL : 0ULL;
        }
    }
    sim_check(&results, ok && (equal == MATCH_FLOOR_VALUES),
              "the engine's floor 2 equals the host's two-level lifting of the frame at every coefficient");

    // the planes, arranged once on the device from floor 2's values
    ok = ok &&
         sim_status_check(&results,
                          !platform_device_room_taken((embed_word)MATCH_FLOOR_VALUES * EMBED_SIZEOF(unsigned short),
                                                      platform_place_g_program_owner, 1, (void **)&device_floor),
                          "device floor") &&
         sim_status_check(
             &results,
             !platform_device_room_taken((embed_word)(MATCH_BITS * MATCH_WORDS) * EMBED_SIZEOF(unsigned int),
                                         platform_place_g_program_owner, 1, (void **)&device_planes),
             "device planes") &&
         sim_status_check(&results,
                          !platform_device_crossed_into(device_floor, floor_values,
                                                        (embed_word)MATCH_FLOOR_VALUES * EMBED_SIZEOF(unsigned short)),
                          "floor write");
    if (ok)
    {
        // floor 2's values fill whole blocks, far fewer than 2^31
        PLATFORM_DEVICE_LAUNCH(match_planes_kernel, (unsigned int)(MATCH_FLOOR_VALUES / MATCH_THREADS),
                               (unsigned int)MATCH_THREADS, 0u, device_floor, device_planes);
        ok = sim_status_check(&results, !platform_device_waited(), "planes launch") &&
             sim_status_check(&results, !platform_device_waited(), "planes run") &&
             sim_status_check(
                 &results,
                 !platform_device_crossed_out(planes, device_planes,
                                              (embed_word)(MATCH_BITS * MATCH_WORDS) * EMBED_SIZEOF(unsigned int)),
                 "planes read");
    }
    unsigned long long bits_matched = 0ULL;
    for (unsigned long long at = 0ULL; ok && (at < MATCH_FLOOR_VALUES); at += 1ULL)
    {
        present[floor_values[at]] = 1u;
        for (unsigned int bit = 0u; bit < MATCH_BITS; bit += 1u)
        {
            const unsigned int plane_bit =
                (planes[((unsigned long long)bit * MATCH_WORDS) + (at / MATCH_WORD_BITS)] >> (at % MATCH_WORD_BITS)) &
                1u;
            bits_matched += (plane_bit == ((floor_values[at] >> bit) & 1u)) ? 1ULL : 0ULL;
        }
    }
    sim_check(&results, ok && (bits_matched == (MATCH_FLOOR_VALUES * MATCH_BITS)),
              "the 16 planes contain every bit of every floor-2 value");

    // the queries: values drawn at keyed positions of floor 2, then values drawn over the lane that floor 2 lacks
    unsigned long long distinct = 0ULL;
    for (unsigned long long value = 0ULL; value < MATCH_VALUES_MAX; value += 1ULL)
    {
        distinct += present[value];
    }
    for (unsigned int query = 0u; ok && (query < MATCH_QUERIES_EACH); query += 1u)
    {
        // the drawn position is below floor 2's count
        queries[query] = floor_values[sim_draw_below(MATCH_KEY ^ MATCH_PRESENT_PURPOSE, query, MATCH_FLOOR_VALUES)];
    }
    unsigned long long absent_counter = 0ULL;
    for (unsigned int query = 0u; ok && (query < MATCH_QUERIES_EACH); query += 1u)
    {
        unsigned int value = 0u;
        do
        {
            // the draw is below the lane's 2^16 values
            value = (unsigned int)sim_draw_below(MATCH_KEY ^ MATCH_ABSENT_PURPOSE, absent_counter, MATCH_VALUES_MAX);
            absent_counter += 1ULL;
        } while (present[value] != 0u);
        queries[MATCH_QUERIES_EACH + query] = value;
    }
    ok = ok &&
         sim_status_check(&results,
                          !platform_device_room_taken((embed_word)MATCH_QUERIES * EMBED_SIZEOF(unsigned int),
                                                      platform_place_g_program_owner, 1, (void **)&device_queries),
                          "device queries") &&
         sim_status_check(
             &results,
             !platform_device_room_taken((embed_word)MATCH_QUERIES * MATCH_WORDS * EMBED_SIZEOF(unsigned int),
                                         platform_place_g_program_owner, 1, (void **)&device_matches),
             "device matches") &&
         sim_status_check(
             &results,
             !platform_device_room_taken((embed_word)MATCH_QUERIES * MATCH_WORDS * EMBED_SIZEOF(unsigned char),
                                         platform_place_g_program_owner, 1, (void **)&device_reads),
             "device reads") &&
         sim_status_check(&results,
                          !platform_device_crossed_into(device_queries, queries,
                                                        (embed_word)MATCH_QUERIES * EMBED_SIZEOF(unsigned int)),
                          "queries write");
    if (ok)
    {
        const unsigned long long threads = (unsigned long long)MATCH_QUERIES * MATCH_WORDS;
        // the grid is far below 2^31 blocks
        PLATFORM_DEVICE_LAUNCH(match_query_kernel, (unsigned int)sim_launch_blocks(threads, MATCH_THREADS),
                               (unsigned int)MATCH_THREADS, 0u, device_planes, device_queries, device_matches,
                               device_reads);
        ok = sim_status_check(&results, !platform_device_waited(), "query launch") &&
             sim_status_check(&results, !platform_device_waited(), "query run") &&
             sim_status_check(
                 &results,
                 !platform_device_crossed_out(matches, device_matches,
                                              (embed_word)MATCH_QUERIES * MATCH_WORDS * EMBED_SIZEOF(unsigned int)),
                 "matches read") &&
             sim_status_check(
                 &results,
                 !platform_device_crossed_out(reads, device_reads,
                                              (embed_word)MATCH_QUERIES * MATCH_WORDS * EMBED_SIZEOF(unsigned char)),
                 "reads read");
    }

    // each query's match set against the host's scan of floor 2, and its reads
    MatchSide sides[2];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = sides, .bytes = EMBED_SIZEOF(sides), .val = 0);
    unsigned long long first_query_cell = MATCH_FLOOR_VALUES;
    for (unsigned int query = 0u; ok && (query < MATCH_QUERIES); query += 1u)
    {
        MatchSide *const side = &sides[query / MATCH_QUERIES_EACH];
        EMBED_CALL(memor.set, MemoriaCfg, .dst = expected,
                   .bytes = (embed_word)MATCH_WORDS * EMBED_SIZEOF(unsigned int), .val = 0);
        for (unsigned long long at = 0ULL; at < MATCH_FLOOR_VALUES; at += 1ULL)
        {
            if ((unsigned int)floor_values[at] == queries[query])
            {
                expected[at / MATCH_WORD_BITS] |= 1u << (at % MATCH_WORD_BITS);
            }
        }
        int same = 1;
        unsigned long long found = 0ULL;
        unsigned long long taken = 0ULL;
        for (unsigned long long word = 0ULL; word < MATCH_WORDS; word += 1ULL)
        {
            const unsigned int got = matches[((unsigned long long)query * MATCH_WORDS) + word];
            same = same && (got == expected[word]);
            found += sim_bits_set((unsigned long long)got);
            taken += reads[((unsigned long long)query * MATCH_WORDS) + word];
            if ((query == 0u) && (got != 0u) && (first_query_cell == MATCH_FLOOR_VALUES))
            {
                // the lowest set bit of a nonzero word, counted up from bit 0
                unsigned int low = 0u;
                while (((got >> low) & 1u) == 0u)
                {
                    low += 1u;
                }
                first_query_cell = (word * MATCH_WORD_BITS) + low;
            }
        }
        side->matched += (same != 0) ? 1ULL : 0ULL;
        side->found += found;
        side->found_max = (found > side->found_max) ? found : side->found_max;
        side->total += taken;
        side->max = (taken > side->max) ? taken : side->max;
    }

    const unsigned long long half = MATCH_SAMPLES / 2ULL;
    const unsigned long long full = MATCH_BITS * MATCH_WORDS;
    VerbaLinea *const line = &results.line;
    mmgr_line_put(line, "  a: one 64^3 camera frame, n = ");
    mmgr_line_decimal(line, MATCH_SAMPLES, 1u);
    mmgr_line_put(line, " samples; floor 2, its 16^3 corner after two levels, m = ");
    mmgr_line_decimal(line, MATCH_FLOOR_VALUES, 1u);
    mmgr_line_put(line, " = n / 64 values, ");
    mmgr_line_decimal(line, distinct, 1u);
    mmgr_line_put(line, " distinct; equal to the host's lifting at ");
    mmgr_line_decimal(line, equal, 1u);
    mmgr_line_put(line, " of ");
    mmgr_line_decimal(line, MATCH_FLOOR_VALUES, 1u);
    mmgr_line_put(line, "\n  the index, built once: the lift read a's n samples and the planes floor 2's m values; ");
    mmgr_line_decimal(line, MATCH_BITS, 1u);
    mmgr_line_put(line, " planes of ");
    mmgr_line_decimal(line, MATCH_WORDS, 1u);
    mmgr_line_put(line, " words\n  a query reads no value: the and over the planes takes at max ");
    mmgr_line_decimal(line, full, 1u);
    mmgr_line_put(line, " plane words, and half of a is ");
    mmgr_line_decimal(line, half, 1u);
    mmgr_line_put(line, " samples\n");
    match_print_side(line, "on floor 2", &sides[0]);
    match_print_side(line, "not on floor 2", &sides[1]);
    if (first_query_cell < MATCH_FLOOR_VALUES)
    {
        const unsigned long long z = first_query_cell / (MATCH_FLOOR_SIDE * MATCH_FLOOR_SIDE);
        const unsigned long long y = (first_query_cell / MATCH_FLOOR_SIDE) % MATCH_FLOOR_SIDE;
        const unsigned long long x = first_query_cell % MATCH_FLOOR_SIDE;
        mmgr_line_put(line, "    the first query, x = ");
        mmgr_line_decimal(line, queries[0], 1u);
        mmgr_line_put(line, ": its first cell on floor 2 is (");
        mmgr_line_decimal(line, z, 1u);
        mmgr_line_put(line, ", ");
        mmgr_line_decimal(line, y, 1u);
        mmgr_line_put(line, ", ");
        mmgr_line_decimal(line, x, 1u);
        mmgr_line_put(line, "), centerd on a's (");
        mmgr_line_decimal(line, 4ULL * z, 1u);
        mmgr_line_put(line, ", ");
        mmgr_line_decimal(line, 4ULL * y, 1u);
        mmgr_line_put(line, ", ");
        mmgr_line_decimal(line, 4ULL * x, 1u);
        mmgr_line_put(line, ")\n");
    }
    sim_check(&results, ok && (sides[0].matched == MATCH_QUERIES_EACH),
              "every value on floor 2 is found at exactly the positions the host's scan finds");
    sim_check(&results, ok && (sides[1].matched == MATCH_QUERIES_EACH) && (sides[1].found == 0ULL),
              "every value not on floor 2 is found nowhere");
    // the query kernel stops at the 16th plane. The reads are valid by construction; the check records that the bound,
    // 16 m / 32 plane words, sits below n / 2
    sim_check(&results, ok && (sides[0].max <= full) && (sides[1].max <= full) && (full < half),
              "no query reads more than 16 m / 32 plane words, below half of a");

    platform_device_given(device_reads, platform_place_g_program_owner);
    platform_device_given(device_matches, platform_place_g_program_owner);
    platform_device_given(device_queries, platform_place_g_program_owner);
    platform_device_given(device_planes, platform_place_g_program_owner);
    platform_device_given(device_floor, platform_place_g_program_owner);
    platform_device_given(device_lanes, platform_place_g_program_owner);
    platform_cell_released(expected, (unsigned int)platform_place_g_program_owner);
    platform_cell_released(present, (unsigned int)platform_place_g_program_owner);
    platform_cell_released(reads, (unsigned int)platform_place_g_program_owner);
    platform_cell_released(matches, (unsigned int)platform_place_g_program_owner);
    platform_cell_released(queries, (unsigned int)platform_place_g_program_owner);
    platform_cell_released(planes, (unsigned int)platform_place_g_program_owner);
    platform_cell_released(floor_host, (unsigned int)platform_place_g_program_owner);
    platform_cell_released(before, (unsigned int)platform_place_g_program_owner);
    platform_cell_released(work, (unsigned int)platform_place_g_program_owner);
    platform_cell_released(floor_values, (unsigned int)platform_place_g_program_owner);
    platform_cell_released(corner, (unsigned int)platform_place_g_program_owner);
    platform_cell_released(crystal, (unsigned int)platform_place_g_program_owner);
    platform_cell_released(lanes, (unsigned int)platform_place_g_program_owner);
    return sim_close(&results, "floor match");
}
