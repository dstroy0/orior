// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// floor_track_main.cu: the scene and main
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/platform/platform_device.h"
#include "floor_track_internal.h"
#include "memoria_operor/memoria_operor.h"

// the tolerances d, and the patch sizes: the body's own cell, then its 27
static const unsigned int s_track_deltas[TRACK_DELTAS] = {0u, 4u, 8u, 16u, 32u, 64u};

static const unsigned int s_track_patch_cells[TRACK_PATCHES] = {1u, TRACK_PATCH_MAX};

// one scene:
//
// - render its frames, take the floor 2 of every frame from the engine, and copy it to the host
// - arrange the planes
// - build a query for every body, step of `stride` frames, patch and tolerance
// - run them, and grade them by the paths of the bodies
static int track_scene(SimResults *results, const char *name, const SimScene *scene, const SimCamera *camera,
                       unsigned long long stride, TrackHost *host, TrackDevice *device,
                       TrackSetting settings[TRACK_PATCHES][TRACK_DELTAS], unsigned int deltas)
{
    const unsigned long long frames = scene->frames;
    unsigned long long clipped = 0ULL;
    int ok = sim_render(results, scene, camera, device->lanes, EMBED_NULL, EMBED_NULL, &clipped);
    sim_check(results, ok && (clipped == 0ULL), "the scene's frames render with nothing clipped");
    const embed_word frame_bytes = (embed_word)(frames * TRACK_SAMPLES) * EMBED_SIZEOF(unsigned short);
    ok =
        ok && (clipped == 0ULL) &&
        sim_status_check(results, !platform_device_crossed_out(host->lanes, device->lanes, frame_bytes), "frames read");
    int lowered = ok;
    unsigned long long equal = 0ULL;
    for (unsigned long long frame = 0ULL; ok && (frame < frames); frame += 1ULL)
    {
        unsigned short *const floor_values = &host->floors[frame * TRACK_FLOOR_VALUES];
        lowered = lowered &&
                  track_floor_engine(&device->lanes[frame * TRACK_SAMPLES], host->crystal, host->corner, floor_values);
        track_floor_host(&host->lanes[frame * TRACK_SAMPLES], host->work, host->before, host->floor_host);
        for (unsigned long long at = 0ULL; lowered && (at < TRACK_FLOOR_VALUES); at += 1ULL)
        {
            equal += (host->floor_host[at] == (long long)floor_values[at]) ? 1ULL : 0ULL;
        }
    }
    sim_check(results, ok && lowered, "the engine's tower lifts every frame and its corner lowers inside the lane");
    ok = ok && lowered;
    sim_check(results, ok && (equal == (frames * TRACK_FLOOR_VALUES)),
              "every frame's floor 2 equals the host's two-level lifting at every coefficient");

    // the planes of every frame, arranged once
    ok = ok && sim_status_check(results,
                                !platform_device_crossed_into(device->floors, host->floors,
                                                              (embed_word)(frames * TRACK_FLOOR_VALUES) *
                                                                  EMBED_SIZEOF(unsigned short)),
                                "floors write");
    for (unsigned long long frame = 0ULL; ok && (frame < frames); frame += 1ULL)
    {
        // floor 2's values fill whole blocks, far fewer than 2^31
        PLATFORM_DEVICE_LAUNCH(track_planes_kernel, (unsigned int)(TRACK_FLOOR_VALUES / TRACK_THREADS),
                               (unsigned int)TRACK_THREADS, 0u, &device->floors[frame * TRACK_FLOOR_VALUES],
                               &device->planes[frame * TRACK_BITS * TRACK_WORDS]);
        ok = sim_status_check(results, !platform_device_waited(), "planes launch");
    }
    ok = ok && sim_status_check(results, !platform_device_waited(), "planes run") &&
         sim_status_check(
             results,
             !platform_device_crossed_out(host->planes, device->planes,
                                          (embed_word)(frames * TRACK_BITS * TRACK_WORDS) * EMBED_SIZEOF(unsigned int)),
             "planes read");
    unsigned long long bits_matched = 0ULL;
    for (unsigned long long frame = 0ULL; ok && (frame < frames); frame += 1ULL)
    {
        for (unsigned long long at = 0ULL; at < TRACK_FLOOR_VALUES; at += 1ULL)
        {
            const unsigned int value = host->floors[(frame * TRACK_FLOOR_VALUES) + at];
            for (unsigned int bit = 0u; bit < TRACK_BITS; bit += 1u)
            {
                const unsigned long long word = (((frame * TRACK_BITS) + bit) * TRACK_WORDS) + (at / TRACK_WORD_BITS);
                const unsigned int plane_bit = (host->planes[word] >> (at % TRACK_WORD_BITS)) & 1u;
                bits_matched += (plane_bit == ((value >> bit) & 1u)) ? 1ULL : 0ULL;
            }
        }
    }
    sim_check(results, ok && (bits_matched == (frames * TRACK_FLOOR_VALUES * TRACK_BITS)),
              "every frame's 16 planes contain every bit of its floor 2");

    // the queries: a body's patch at frame t, its values' ranges, searched in frame t + stride
    unsigned int count = 0u;
    for (unsigned int index = 0u; ok && (index < scene->bodies); index += 1u)
    {
        const SimBody *const body = &scene->body[index];
        for (unsigned long long frame = 0ULL; (frame + stride) < frames; frame += 1ULL)
        {
            const unsigned long long from = track_body_cell(body, frame);
            const unsigned long long truth = track_body_cell(body, frame + stride);
            const int clear = track_clear(scene, index, frame, stride, from, truth);
            // the cell's coordinates on floor 2, each below 16
            const long long center[SIM_AXES] = {(long long)(from / (TRACK_FLOOR_SIDE * TRACK_FLOOR_SIDE)),
                                                (long long)((from / TRACK_FLOOR_SIDE) % TRACK_FLOOR_SIDE),
                                                (long long)(from % TRACK_FLOOR_SIDE)};
            for (unsigned int patch = 0u; patch < TRACK_PATCHES; patch += 1u)
            {
                for (unsigned int delta = 0u; delta < deltas; delta += 1u)
                {
                    TrackQuery *const query = &host->queries[count];
                    EMBED_CALL(memor.set, MemoriaCfg, .dst = query, .bytes = EMBED_SIZEOF(*query), .val = 0);
                    // frame t + stride is below the scene's frame count, far under 2^32
                    query->frame = (unsigned int)(frame + stride);
                    for (unsigned int cell = 0u; cell < TRACK_PATCH_MAX; cell += 1u)
                    {
                        // the center first, then the other 26 in order. Each digit of the order is 0, 1 or 2,
                        // and every step is -1, 0 or 1 after the call takes the digit as signed
                        const unsigned int order = (cell == 0u) ? 13u : ((cell <= 13u) ? (cell - 1u) : cell);
                        const int step[SIM_AXES] = {(int)(order / 9u) - 1, (int)((order / 3u) % 3u) - 1,
                                                    (int)(order % 3u) - 1};
                        const long long at[SIM_AXES] = {center[0] + step[0], center[1] + step[1], center[2] + step[2]};
                        const long long side = (long long)TRACK_FLOOR_SIDE;
                        const int inside = (at[0] >= 0LL) && (at[0] < side) && (at[1] >= 0LL) && (at[1] < side) &&
                                           (at[2] >= 0LL) && (at[2] < side);
                        if ((inside == 0) || (query->count >= s_track_patch_cells[patch]))
                        {
                            continue;
                        }
                        // the cell is inside floor 2 just above. Its position is non-negative and below 2^12
                        const unsigned long long place =
                            (unsigned long long)((((at[0] * side) + at[1]) * side) + at[2]);
                        const unsigned int value = host->floors[(frame * TRACK_FLOOR_VALUES) + place];
                        const unsigned int range = s_track_deltas[delta];
                        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = query->step[query->count], .src = step,
                                   .bytes = EMBED_SIZEOF(step));
                        query->low[query->count] = (value > range) ? (value - range) : 0u;
                        query->high[query->count] =
                            ((TRACK_VALUE_MAX - value) > range) ? (value + range) : TRACK_VALUE_MAX;
                        query->count += 1u;
                    }
                    host->truths[count].patch = patch;
                    host->truths[count].delta = delta;
                    host->truths[count].from = from;
                    host->truths[count].truth = truth;
                    host->truths[count].clear = clear;
                    count += 1u;
                }
            }
        }
    }
    ok = ok && sim_status_check(results,
                                !platform_device_crossed_into(device->queries, host->queries,
                                                              (embed_word)count * EMBED_SIZEOF(TrackQuery)),
                                "queries write");
    if (ok && (count != 0u))
    {
        PLATFORM_DEVICE_LAUNCH(track_query_kernel, count, (unsigned int)TRACK_WORDS, 0u, device->planes,
                               device->queries, device->candidates, device->reads);
        ok =
            sim_status_check(results, !platform_device_waited(), "query launch") &&
            sim_status_check(results, !platform_device_waited(), "query run") &&
            sim_status_check(results,
                             !platform_device_crossed_out(host->candidates, device->candidates,
                                                          (embed_word)count * TRACK_WORDS * EMBED_SIZEOF(unsigned int)),
                             "candidates read") &&
            sim_status_check(results,
                             !platform_device_crossed_out(host->reads, device->reads,
                                                          (embed_word)count * TRACK_WORDS * EMBED_SIZEOF(unsigned int)),
                             "reads read");
    }

    // every candidate set against the host's scan, then graded by the body's path
    unsigned long long scanned = 0ULL;
    for (unsigned int index = 0u; ok && (index < count); index += 1u)
    {
        const TrackQuery *const query = &host->queries[index];
        const TrackTruth *const truth = &host->truths[index];
        TrackSetting *const setting = &settings[truth->patch][truth->delta];
        track_scan(query, &host->floors[(unsigned long long)query->frame * TRACK_FLOOR_VALUES], host->expected);
        const unsigned int *const found = &host->candidates[(unsigned long long)index * TRACK_WORDS];
        int same = 1;
        unsigned long long candidates = 0ULL;
        unsigned long long gated = 0ULL;
        unsigned long long taken = 0ULL;
        for (unsigned long long word = 0ULL; word < TRACK_WORDS; word += 1ULL)
        {
            same = same && (found[word] == host->expected[word]);
            candidates += sim_bits_set((unsigned long long)found[word]);
            taken += host->reads[((unsigned long long)index * TRACK_WORDS) + word];
            for (unsigned int bit = 0u; bit < TRACK_WORD_BITS; bit += 1u)
            {
                if (((found[word] >> bit) & 1u) != 0u)
                {
                    gated += (track_gated(truth->from, (word * TRACK_WORD_BITS) + bit) != 0) ? 1ULL : 0ULL;
                }
            }
        }
        const int hit = ((found[truth->truth / TRACK_WORD_BITS] >> (truth->truth % TRACK_WORD_BITS)) & 1u) != 0u;
        scanned += (same != 0) ? 1ULL : 0ULL;
        setting->queries += 1ULL;
        setting->hits += (hit != 0) ? 1ULL : 0ULL;
        setting->candidates += candidates;
        setting->candidates_max = (candidates > setting->candidates_max) ? candidates : setting->candidates_max;
        setting->gated += gated;
        setting->alone += ((hit != 0) && (gated == 1ULL)) ? 1ULL : 0ULL;
        setting->reads += taken;
        setting->reads_max = (taken > setting->reads_max) ? taken : setting->reads_max;
        setting->clear += (truth->clear != 0) ? 1ULL : 0ULL;
        setting->clear_hits += ((truth->clear != 0) && (hit != 0)) ? 1ULL : 0ULL;
    }
    sim_check(results, ok && (scanned == count),
              "every candidate set equals the host's scan of the later frame's floor 2");

    VerbaLinea *const line = &results->line;
    mmgr_line_put(line, "  ");
    mmgr_line_put(line, name);
    mmgr_line_put(line, ": ");
    mmgr_line_decimal(line, scene->bodies, 1u);
    mmgr_line_put(line, " bodies over ");
    mmgr_line_decimal(line, frames, 1u);
    mmgr_line_put(line, " frames, frame t to t + ");
    mmgr_line_decimal(line, stride, 1u);
    mmgr_line_put(line, ", ");
    mmgr_line_decimal(line, count, 1u);
    mmgr_line_put(line, " queries; half of a frame is ");
    mmgr_line_decimal(line, TRACK_SAMPLES / 2ULL, 1u);
    mmgr_line_put(line, " samples, ");
    mmgr_line_decimal(line, TRACK_SAMPLES, 1u);
    mmgr_line_put(line, " bytes\n");
    for (unsigned int patch = 0u; patch < TRACK_PATCHES; patch += 1u)
    {
        for (unsigned int delta = 0u; delta < deltas; delta += 1u)
        {
            const TrackSetting *const setting = &settings[patch][delta];
            mmgr_line_put(line, "    patch ");
            mmgr_line_decimal_columns(line, s_track_patch_cells[patch], 2u);
            mmgr_line_put(line, ", d ");
            mmgr_line_decimal_columns(line, s_track_deltas[delta], 2u);
            mmgr_line_put(line, ": found ");
            mmgr_line_decimal(line, setting->hits, 1u);
            mmgr_line_put(line, " of ");
            mmgr_line_decimal(line, setting->queries, 1u);
            mmgr_line_put(line, " (clear steps ");
            mmgr_line_decimal(line, setting->clear_hits, 1u);
            mmgr_line_put(line, " of ");
            mmgr_line_decimal(line, setting->clear, 1u);
            mmgr_line_put(line, "), alone in the gate on ");
            mmgr_line_decimal(line, setting->alone, 1u);
            mmgr_line_put(line, "; candidates a query ");
            sim_fraction_print(line, setting->candidates, setting->queries, 2u);
            mmgr_line_put(line, " (max ");
            mmgr_line_decimal(line, setting->candidates_max, 1u);
            mmgr_line_put(line, "), in the gate ");
            sim_fraction_print(line, setting->gated, setting->queries, 2u);
            mmgr_line_put(line, "; plane words read ");
            sim_fraction_print(line, setting->reads, setting->queries, 1u);
            mmgr_line_put(line, " (max ");
            mmgr_line_decimal(line, setting->reads_max, 1u);
            mmgr_line_put(line, ", ");
            mmgr_line_decimal(line, 4ULL * setting->reads_max, 1u);
            mmgr_line_put(line, " bytes)\n");
        }
    }
    sim_flush(results);
    return ok;
}

// What the sim puts on the device at once. The rooms stay for the whole run. They are the frames of the longest scene,
// floor 2 and its planes for every frame, and the queries. They also hold the candidate word and reads of each query
// for every word. Beside
// them go the tower's pool for one frame and a render of the most bodies. A render takes no truth
static unsigned long long track_declared(void)
{
    SimScene widest;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &widest, .bytes = EMBED_SIZEOF(widest), .val = 0);
    widest.frames = TRACK_FRAMES_MAX;
    widest.bodies = TRACK_BODIES_MAX;
    return platform_cell_bytes(TRACK_FRAMES_MAX * TRACK_SAMPLES * EMBED_SIZEOF(unsigned short)) +
           platform_cell_bytes(TRACK_FRAMES_MAX * TRACK_FLOOR_VALUES * EMBED_SIZEOF(unsigned short)) +
           platform_cell_bytes(TRACK_FRAMES_MAX * TRACK_BITS * TRACK_WORDS * EMBED_SIZEOF(unsigned int)) +
           platform_cell_bytes(TRACK_QUERIES_MAX * EMBED_SIZEOF(TrackQuery)) +
           (2ULL * platform_cell_bytes(TRACK_QUERIES_MAX * TRACK_WORDS * EMBED_SIZEOF(unsigned int))) +
           tower_reserve_bytes(TRACK_SAMPLES) + sim_render_bytes(&widest, 0);
}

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
    TrackHost host;
    host.lanes = (unsigned short *)platform_cell_taken((embed_word)(TRACK_FRAMES_MAX * TRACK_SAMPLES) *
                                                           EMBED_SIZEOF(unsigned short),
                                                       platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    host.crystal = (int *)platform_cell_taken((embed_word)TRACK_SAMPLES * EMBED_SIZEOF(int),
                                              platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    host.corner = (int *)platform_cell_taken((embed_word)TRACK_FLOOR_VALUES * EMBED_SIZEOF(int),
                                             platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    host.floors = (unsigned short *)platform_cell_taken((embed_word)(TRACK_FRAMES_MAX * TRACK_FLOOR_VALUES) *
                                                            EMBED_SIZEOF(unsigned short),
                                                        platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    host.work = (long long *)platform_cell_taken((embed_word)TRACK_SAMPLES * EMBED_SIZEOF(long long),
                                                 platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    host.before = (long long *)platform_cell_taken((embed_word)TRACK_SAMPLES * EMBED_SIZEOF(long long),
                                                   platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    host.floor_host = (long long *)platform_cell_taken((embed_word)TRACK_FLOOR_VALUES * EMBED_SIZEOF(long long),
                                                       platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    host.planes = (unsigned int *)platform_cell_taken((embed_word)(TRACK_FRAMES_MAX * TRACK_BITS * TRACK_WORDS) *
                                                          EMBED_SIZEOF(unsigned int),
                                                      platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    host.queries = (TrackQuery *)platform_cell_taken((embed_word)TRACK_QUERIES_MAX * EMBED_SIZEOF(TrackQuery),
                                                     platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    host.truths = (TrackTruth *)platform_cell_taken((embed_word)TRACK_QUERIES_MAX * EMBED_SIZEOF(TrackTruth),
                                                    platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    host.candidates =
        (unsigned int *)platform_cell_taken((embed_word)(TRACK_QUERIES_MAX * TRACK_WORDS) * EMBED_SIZEOF(unsigned int),
                                            platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    host.reads =
        (unsigned int *)platform_cell_taken((embed_word)(TRACK_QUERIES_MAX * TRACK_WORDS) * EMBED_SIZEOF(unsigned int),
                                            platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    host.expected = (unsigned int *)platform_cell_taken((embed_word)TRACK_WORDS * EMBED_SIZEOF(unsigned int),
                                                        platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    int ok = (host.lanes != EMBED_NULL) && (host.crystal != EMBED_NULL) && (host.corner != EMBED_NULL) &&
             (host.floors != EMBED_NULL) && (host.work != EMBED_NULL) && (host.before != EMBED_NULL) &&
             (host.floor_host != EMBED_NULL) && (host.planes != EMBED_NULL) && (host.queries != EMBED_NULL) &&
             (host.truths != EMBED_NULL) && (host.candidates != EMBED_NULL) && (host.reads != EMBED_NULL) &&
             (host.expected != EMBED_NULL);
    sim_check(&results, ok, "the host buffers are allocated");
    ok = ok && sim_job_submit(&results, "floor_track", count, arguments, track_declared());
    TrackDevice device;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &device, .bytes = EMBED_SIZEOF(device), .val = 0);
    ok = ok &&
         sim_status_check(
             &results,
             !platform_device_room_taken((embed_word)(TRACK_FRAMES_MAX * TRACK_SAMPLES) * EMBED_SIZEOF(unsigned short),
                                         platform_place_g_program_owner, 1, (void **)&device.lanes),
             "device frames") &&
         sim_status_check(&results,
                          !platform_device_room_taken((embed_word)(TRACK_FRAMES_MAX * TRACK_FLOOR_VALUES) *
                                                          EMBED_SIZEOF(unsigned short),
                                                      platform_place_g_program_owner, 1, (void **)&device.floors),
                          "device floors") &&
         sim_status_check(&results,
                          !platform_device_room_taken((embed_word)(TRACK_FRAMES_MAX * TRACK_BITS * TRACK_WORDS) *
                                                          EMBED_SIZEOF(unsigned int),
                                                      platform_place_g_program_owner, 1, (void **)&device.planes),
                          "device planes") &&
         sim_status_check(&results,
                          !platform_device_room_taken((embed_word)TRACK_QUERIES_MAX * EMBED_SIZEOF(TrackQuery),
                                                      platform_place_g_program_owner, 1, (void **)&device.queries),
                          "device queries") &&
         sim_status_check(
             &results,
             !platform_device_room_taken((embed_word)(TRACK_QUERIES_MAX * TRACK_WORDS) * EMBED_SIZEOF(unsigned int),
                                         platform_place_g_program_owner, 1, (void **)&device.candidates),
             "device candidates") &&
         sim_status_check(
             &results,
             !platform_device_room_taken((embed_word)(TRACK_QUERIES_MAX * TRACK_WORDS) * EMBED_SIZEOF(unsigned int),
                                         platform_place_g_program_owner, 1, (void **)&device.reads),
             "device reads");

    // the control: every body a floor-2 cell a frame, no noise, no ramp, no pattern. Floor 2 translates exactly
    SimBody control_body[TRACK_CONTROL_BODIES];
    SimScene control;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &control, .bytes = EMBED_SIZEOF(control), .val = 0);
    control.frames = TRACK_CONTROL_FRAMES;
    control.extent[0] = TRACK_SIDE;
    control.extent[1] = TRACK_SIDE;
    control.extent[2] = TRACK_SIDE;
    control.background = 200ULL;
    control.bodies = TRACK_CONTROL_BODIES;
    track_control_bodies(control_body, TRACK_CONTROL_FRAMES);
    control.body = control_body;
    SimCamera still;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &still, .bytes = EMBED_SIZEOF(still), .val = 0);
    still.key = TRACK_KEY;
    still.offset = 100ULL;
    still.gain = 1ULL;
    TrackSetting control_settings[TRACK_PATCHES][TRACK_DELTAS];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = control_settings, .bytes = EMBED_SIZEOF(control_settings), .val = 0);
    ok = ok && track_scene(&results, "control, a cell a frame, no noise", &control, &still, 1ULL, &host, &device,
                           control_settings, 1u);
    sim_check(&results,
              ok && (control_settings[0][0].hits == control_settings[0][0].queries) &&
                  (control_settings[1][0].hits == control_settings[1][0].queries),
              "the control finds every body at its true next cell at d = 0, by its own cell and by its 27");

    // the camera law: bodies a voxel a frame, shot and read noise, the ramp and the fixed pattern
    SimBody camera_body[TRACK_CAMERA_BODIES];
    SimScene scene;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &scene, .bytes = EMBED_SIZEOF(scene), .val = 0);
    scene.frames = TRACK_CAMERA_FRAMES;
    scene.extent[0] = TRACK_SIDE;
    scene.extent[1] = TRACK_SIDE;
    scene.extent[2] = TRACK_SIDE;
    scene.background = 200ULL;
    scene.ramp = 1ULL;
    scene.bodies = TRACK_CAMERA_BODIES;
    SimDraws draws;
    draws.key = TRACK_KEY ^ TRACK_FOUNDER_PURPOSE;
    draws.counter = 0ULL;
    sim_founders_draw(&draws, &scene, camera_body, TRACK_CAMERA_BODIES);
    scene.body = camera_body;
    SimCamera camera;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &camera, .bytes = EMBED_SIZEOF(camera), .val = 0);
    camera.key = TRACK_KEY;
    camera.offset = 100ULL;
    camera.gain = 1ULL;
    camera.read_square = 3ULL;
    camera.pattern_range = 8ULL;
    camera.shot = 1ULL;
    TrackSetting camera_settings[TRACK_PATCHES][TRACK_DELTAS];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = camera_settings, .bytes = EMBED_SIZEOF(camera_settings), .val = 0);
    ok = ok && track_scene(&results, "camera law, a voxel a frame", &scene, &camera, 1ULL, &host, &device,
                           camera_settings, TRACK_DELTAS);
    // the floor's own time step: over 2^2 frames a body moving a whole voxel a frame moves whole floor-2 cells
    TrackSetting floor_step_settings[TRACK_PATCHES][TRACK_DELTAS];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = floor_step_settings, .bytes = EMBED_SIZEOF(floor_step_settings), .val = 0);
    ok = ok && track_scene(&results, "camera law, a voxel a frame", &scene, &camera, (unsigned long long)TRACK_CELL,
                           &host, &device, floor_step_settings, TRACK_DELTAS);
    // the same bodies with no noise, ramp or pattern: what the time step of the floor leaves with no noise
    SimScene quiet = scene;
    quiet.ramp = 0ULL;
    TrackSetting quiet_settings[TRACK_PATCHES][TRACK_DELTAS];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = quiet_settings, .bytes = EMBED_SIZEOF(quiet_settings), .val = 0);
    ok = ok && track_scene(&results, "the camera law's bodies, no noise", &quiet, &still,
                           (unsigned long long)TRACK_CELL, &host, &device, quiet_settings, TRACK_DELTAS);

    // the first three of those bodies spread along z. No body reaches another's footprint, with the camera's noise
    // and without it
    SimBody sparse_body[TRACK_SPARSE_BODIES];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = sparse_body, .src = camera_body, .bytes = EMBED_SIZEOF(sparse_body));
    for (unsigned int index = 0u; index < TRACK_SPARSE_BODIES; index += 1u)
    {
        sparse_body[index].center[0] = TRACK_SPARSE_FIRST_Z + ((long long)index * TRACK_SPARSE_Z_STEP);
    }
    SimScene sparse = scene;
    sparse.bodies = TRACK_SPARSE_BODIES;
    sparse.body = sparse_body;
    TrackSetting sparse_settings[TRACK_PATCHES][TRACK_DELTAS];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = sparse_settings, .bytes = EMBED_SIZEOF(sparse_settings), .val = 0);
    ok = ok && track_scene(&results, "three bodies apart, camera law", &sparse, &camera, (unsigned long long)TRACK_CELL,
                           &host, &device, sparse_settings, TRACK_DELTAS);
    SimScene sparse_quiet = sparse;
    sparse_quiet.ramp = 0ULL;
    TrackSetting sparse_quiet_settings[TRACK_PATCHES][TRACK_DELTAS];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = sparse_quiet_settings, .bytes = EMBED_SIZEOF(sparse_quiet_settings),
               .val = 0);
    ok = ok && track_scene(&results, "three bodies apart, no noise", &sparse_quiet, &still,
                           (unsigned long long)TRACK_CELL, &host, &device, sparse_quiet_settings, TRACK_DELTAS);
    mmgr_line_put(&results.line, "  clear steps among the three, no noise: ");
    mmgr_line_decimal(&results.line, sparse_quiet_settings[1][0].clear, 1u);
    mmgr_line_put(&results.line, " of ");
    mmgr_line_decimal(&results.line, sparse_quiet_settings[1][0].queries, 1u);
    mmgr_line_put(&results.line, "\n");
    sim_check(&results,
              ok && (sparse_quiet_settings[1][0].clear != 0ULL) &&
                  (sparse_quiet_settings[0][0].clear_hits == sparse_quiet_settings[0][0].clear) &&
                  (sparse_quiet_settings[1][0].clear_hits == sparse_quiet_settings[1][0].clear),
              "at floor 2's time step every clear step is found at d = 0, by its own cell and by its 27");
    unsigned long long max = 0ULL;
    for (unsigned int patch = 0u; patch < TRACK_PATCHES; patch += 1u)
    {
        for (unsigned int delta = 0u; delta < TRACK_DELTAS; delta += 1u)
        {
            max = (camera_settings[patch][delta].reads_max > max) ? camera_settings[patch][delta].reads_max : max;
            max =
                (floor_step_settings[patch][delta].reads_max > max) ? floor_step_settings[patch][delta].reads_max : max;
            max = (quiet_settings[patch][delta].reads_max > max) ? quiet_settings[patch][delta].reads_max : max;
            max = (sparse_settings[patch][delta].reads_max > max) ? sparse_settings[patch][delta].reads_max : max;
            const unsigned long long quiet_max = sparse_quiet_settings[patch][delta].reads_max;
            max = (quiet_max > max) ? quiet_max : max;
        }
    }
    max = (control_settings[1][0].reads_max > max) ? control_settings[1][0].reads_max : max;
    mmgr_line_put(&results.line, "  the max plane words any query read: ");
    mmgr_line_decimal(&results.line, max, 1u);
    mmgr_line_put(&results.line, ", ");
    mmgr_line_decimal(&results.line, 4ULL * max, 1u);
    mmgr_line_put(&results.line, " bytes, against half of a frame, ");
    mmgr_line_decimal(&results.line, TRACK_SAMPLES, 1u);
    mmgr_line_put(&results.line, " bytes\n");
    // a plane word is 4 bytes and a sample 2. Half of a frame's samples is TRACK_SAMPLES bytes
    sim_check(&results, ok && ((4ULL * max) < TRACK_SAMPLES),
              "no query reads as many bytes of planes as half of a frame contains");

    platform_device_given(device.reads, platform_place_g_program_owner);
    platform_device_given(device.candidates, platform_place_g_program_owner);
    platform_device_given(device.queries, platform_place_g_program_owner);
    platform_device_given(device.planes, platform_place_g_program_owner);
    platform_device_given(device.floors, platform_place_g_program_owner);
    platform_device_given(device.lanes, platform_place_g_program_owner);
    platform_cell_released(host.expected, platform_place_g_program_owner);
    platform_cell_released(host.reads, platform_place_g_program_owner);
    platform_cell_released(host.candidates, platform_place_g_program_owner);
    platform_cell_released(host.truths, platform_place_g_program_owner);
    platform_cell_released(host.queries, platform_place_g_program_owner);
    platform_cell_released(host.planes, platform_place_g_program_owner);
    platform_cell_released(host.floor_host, platform_place_g_program_owner);
    platform_cell_released(host.before, platform_place_g_program_owner);
    platform_cell_released(host.work, platform_place_g_program_owner);
    platform_cell_released(host.floors, platform_place_g_program_owner);
    platform_cell_released(host.corner, platform_place_g_program_owner);
    platform_cell_released(host.crystal, platform_place_g_program_owner);
    platform_cell_released(host.lanes, platform_place_g_program_owner);
    return sim_close(&results, "floor track");
}
