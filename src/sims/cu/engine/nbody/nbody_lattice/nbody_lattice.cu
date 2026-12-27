// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#include "../../../../../../includes/file_defs/qry/writer/qry_member.h"
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/platform/platform_device.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "sim_camera.h"

#define LATTICE_KEY 0x4E424F4459ULL

#define LATTICE_FRAMES 24ULL

#define LATTICE_DEPTH 20ULL

#define LATTICE_ROWS 96ULL

#define LATTICE_COLUMNS 96ULL

#define LATTICE_FOUNDERS 10u

#define LATTICE_DIVISIONS 3u

#define LATTICE_BODIES (LATTICE_FOUNDERS + (2u * LATTICE_DIVISIONS))

#define LATTICE_SIGMAS_SQUARED 25ULL

#define LATTICE_SECOND_MOMENT_PARTS 100ULL

// The bytes of one row of the truth table at max. A row has seven numbers of 20 digits and a sign at max. Each number
// has a tab or the newline after it
#define LATTICE_TRUTH_ROW_BYTES 256ULL

static void lattice_scene(SimScene *scene, SimBody *body)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = scene, .bytes = EMBED_SIZEOF(*scene), .val = 0);
    scene->frames = LATTICE_FRAMES;
    scene->extent[0] = LATTICE_DEPTH;
    scene->extent[1] = LATTICE_ROWS;
    scene->extent[2] = LATTICE_COLUMNS;
    scene->background = 40ULL;
    scene->ramp = 2ULL;
    scene->bodies = LATTICE_BODIES;
    scene->body = body;
    SimDraws draws;
    draws.key = LATTICE_KEY;
    draws.counter = 0ULL;
    sim_founders_draw(&draws, scene, body, LATTICE_FOUNDERS);
    for (unsigned int division = 0u; division < LATTICE_DIVISIONS; division += 1u)
    {
        SimBody *const parent = &body[division];
        const unsigned long long frame = 8ULL + (4ULL * division);
        parent->ended = frame;
        for (unsigned int side = 0u; side < 2u; side += 1u)
        {
            SimBody *const daughter = &body[LATTICE_FOUNDERS + (2u * division) + side];
            const long long sign = (side == 0u) ? -1LL : 1LL;
            *daughter = *parent;
            for (unsigned int axis = 0u; axis < SIM_AXES; axis += 1u)
            {
                daughter->center[axis] = sim_body_at(parent, frame, axis);
            }
            daughter->center[1] += sign * (parent->range[1] / 2LL);
            daughter->velocity[1] = parent->velocity[1] + sign;
            daughter->range[1] = (parent->range[1] + 1LL) / 2LL + 1LL;
            daughter->born = frame;
            daughter->ended = LATTICE_FRAMES;
            daughter->parent = division;
        }
    }
}

static void lattice_camera(SimCamera *camera)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = camera, .bytes = EMBED_SIZEOF(*camera), .val = 0);
    camera->key = LATTICE_KEY;
    camera->offset = 100ULL;
    camera->gain = 1ULL;
    camera->read_square = 3ULL;
    camera->pattern_range = 8ULL;
    camera->shot = 1ULL;
}

static void lattice_print_rational(VerbaLinea *line, unsigned long long numerator, unsigned long long denominator)
{
    if (denominator == 0ULL)
    {
        mmgr_line_put(line, "   gone");
        return;
    }
    sim_fraction_print(line, numerator, denominator, 3u);
}

static void lattice_print_scene(SimResults *results, const SimScene *scene, const unsigned long long *truth)
{
    VerbaLinea *const line = &results->line;
    mmgr_line_put(line, "  a synthetic n-body lattice under the camera law\n");
    mmgr_line_put(line, "  ");
    mmgr_line_decimal(line, scene->frames, 1u);
    mmgr_line_put(line, " frames of ");
    mmgr_line_decimal(line, scene->extent[0], 1u);
    mmgr_line_put(line, " x ");
    mmgr_line_decimal(line, scene->extent[1], 1u);
    mmgr_line_put(line, " x ");
    mmgr_line_decimal(line, scene->extent[2], 1u);
    mmgr_line_put(line, ", ");
    mmgr_line_decimal(line, scene->bodies, 1u);
    mmgr_line_put(line, " bodies (");
    mmgr_line_decimal(line, LATTICE_FOUNDERS, 1u);
    mmgr_line_put(line, " founders, ");
    mmgr_line_decimal(line, LATTICE_DIVISIONS, 1u);
    mmgr_line_put(line, " divisions)\n");
    mmgr_line_put(line, "  body parent born ended  first centroid z, y, x (exact, truncated to 3 places)   mass\n");
    for (unsigned int index = 0u; index < scene->bodies; index += 1u)
    {
        const SimBody *const body = &scene->body[index];
        const unsigned long long *const field = &truth[((body->born * scene->bodies) + index) * SIM_TRUTH_FIELDS];
        mmgr_line_put(line, "  ");
        mmgr_line_decimal_columns(line, index, 4u);
        mmgr_line_ch(line, ' ');
        if (body->parent < 0LL)
        {
            mmgr_line_put(line, "     -");
        }
        else
        {
            // a parent index is non-negative here
            mmgr_line_decimal_columns(line, (unsigned long long)body->parent, 6u);
        }
        mmgr_line_ch(line, ' ');
        mmgr_line_decimal_columns(line, body->born, 4u);
        mmgr_line_ch(line, ' ');
        mmgr_line_decimal_columns(line, body->ended, 5u);
        mmgr_line_put(line, "  ");
        for (unsigned int axis = 0u; axis < SIM_AXES; axis += 1u)
        {
            lattice_print_rational(line, field[1u + axis], field[0]);
            mmgr_line_put(line, (axis + 1u < SIM_AXES) ? ", " : "");
        }
        mmgr_line_put(line, "   ");
        mmgr_line_decimal(line, field[0], 1u);
        mmgr_line_ch(line, '\n');
    }
}

static int lattice_write_npy(const char *path, const SimScene *scene, const unsigned short *lanes)
{
    char head[128];
    VerbaLinea line;
    line.out = head;
    line.capacity = EMBED_SIZEOF(head);
    line.at = 0ULL;
    mmgr_line_put(&line, "{'descr': '<u2', 'fortran_order': False, 'shape': (");
    mmgr_line_decimal(&line, scene->frames, 1u);
    for (unsigned int axis = 0u; axis < SIM_AXES; axis += 1u)
    {
        mmgr_line_put(&line, ", ");
        mmgr_line_decimal(&line, scene->extent[axis], 1u);
    }
    mmgr_line_put(&line, "), }");
    while (((10ULL + line.at + 1ULL) % 64ULL) != 0ULL)
    {
        mmgr_line_ch(&line, ' ');
    }
    mmgr_line_ch(&line, '\n');
    const unsigned char magic[10] = {0x93u, 'N', 'U', 'M', 'P', 'Y', 1u, 0u,
                                     // the header length is below 128, one byte, stored little endian
                                     (unsigned char)(line.at & 0xFFULL), (unsigned char)(line.at >> 8u)};
    const unsigned long long lanes_bytes = scene->frames * sim_scene_voxels(scene) * EMBED_SIZEOF(unsigned short);
    // The file goes in one cell of the temporary tier, at the count of its bytes, as krep_file_begun takes a k-file.
    // It holds the magic, the header, then the lanes. The cell has one more byte for the terminator of the line. The
    // run's writer then takes the file whole
    const unsigned long long bytes = EMBED_SIZEOF(magic) + line.at + lanes_bytes;
    char *const file = (char *)platform_cell_taken(bytes + 1ULL, (unsigned int)platform_place_g_program_owner,
                                                   PLATFORM_TIER_TEMPORARY);
    if (file == EMBED_NULL)
    {
        return 0;
    }
    // a cell that the process holds has a size that an embed_word counts
    VerbaLinea whole = mmgr_line_over(file, (embed_word)(bytes + 1ULL));
    (void)mmgr_line_put_n(&whole, (const char *)magic, EMBED_SIZEOF(magic));
    (void)mmgr_line_put_n(&whole, head, (embed_word)line.at);
    (void)mmgr_line_put_n(&whole, (const char *)lanes, (embed_word)lanes_bytes);
    const int written =
        (mmgr_line_ok(&whole) != 0) && (whole.at == bytes) && (qry_member_written(path, file, whole.at) != 0ULL);
    platform_cell_released(file, (unsigned int)platform_place_g_program_owner);
    return written;
}

static int lattice_write_truth(const char *path, const SimScene *scene, const unsigned long long *truth)
{
    // The table goes in one cell of the temporary tier, at a count known before it fills. It holds the head and one
    // row for each body of each frame, each row at max LATTICE_TRUTH_ROW_BYTES. Then comes the terminator of the
    // line. The run's writer then takes the table whole
    const unsigned long long room = (((scene->frames * scene->bodies) + 1ULL) * LATTICE_TRUTH_ROW_BYTES) + 1ULL;
    char *const table =
        (char *)platform_cell_taken(room, (unsigned int)platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (table == EMBED_NULL)
    {
        return 0;
    }
    // a cell that the process holds has a size that an embed_word counts
    VerbaLinea line = mmgr_line_over(table, (embed_word)room);
    mmgr_line_put(&line, "frame\tbody\tparent\tmass\tsum_z\tsum_y\tsum_x\n");
    for (unsigned long long frame = 0ULL; frame < scene->frames; frame += 1ULL)
    {
        for (unsigned int index = 0u; index < scene->bodies; index += 1u)
        {
            const unsigned long long *const field = &truth[((frame * scene->bodies) + index) * SIM_TRUTH_FIELDS];
            if (field[0] == 0ULL)
            {
                continue;
            }
            mmgr_line_decimal(&line, frame, 1u);
            mmgr_line_ch(&line, '\t');
            mmgr_line_decimal(&line, index, 1u);
            mmgr_line_ch(&line, '\t');
            mmgr_line_decimal_signed(&line, scene->body[index].parent);
            for (unsigned int word = 0u; word < SIM_TRUTH_FIELDS; word += 1u)
            {
                mmgr_line_ch(&line, '\t');
                mmgr_line_decimal(&line, field[word], 1u);
            }
            mmgr_line_ch(&line, '\n');
        }
    }
    const int written = (mmgr_line_ok(&line) != 0) && (qry_member_written(path, table, line.at) != 0ULL);
    platform_cell_released(table, (unsigned int)platform_place_g_program_owner);
    return written;
}

static void lattice_moments(SimResults *results, const SimScene *scene, const SimCamera *camera,
                            const unsigned short *lanes, const unsigned int *signal)
{
    const unsigned long long voxels = sim_scene_voxels(scene);
    const unsigned long long lanes_count = scene->frames * voxels;
    long long first = 0LL;
    unsigned long long second = 0ULL;
    unsigned long long expected = 0ULL;
    for (unsigned long long index = 0ULL; index < lanes_count; index += 1ULL)
    {
        const unsigned long long voxel = index % voxels;
        // a lane, its pattern, offset and gained signal are each far below 2^31
        const long long residual = (long long)lanes[index] - (long long)camera->offset -
                                   (long long)sim_pattern(camera, voxel) -
                                   ((long long)camera->gain * (long long)signal[index]);
        first += residual;
        // a residual's magnitude is far below 2^31: its square fits 64 bits
        second += (unsigned long long)(residual * residual);
        expected += (camera->gain * camera->gain * signal[index]) + camera->read_square;
    }
    // the first moment's magnitude is below 2^31 in this scene: its square fits 64 bits
    const unsigned long long first_square = (unsigned long long)(first * first);
    const unsigned long long apart = (second > expected) ? (second - expected) : (expected - second);
    VerbaLinea *const line = &results->line;
    mmgr_line_put(line, "  camera law over ");
    mmgr_line_decimal(line, lanes_count, 1u);
    mmgr_line_put(line, " lanes: gain ");
    mmgr_line_decimal(line, camera->gain, 1u);
    mmgr_line_put(line, ", read variance ");
    mmgr_line_decimal(line, camera->read_square, 1u);
    mmgr_line_put(line, ", offset ");
    mmgr_line_decimal(line, camera->offset, 1u);
    mmgr_line_put(line, ", fixed pattern 0 to ");
    mmgr_line_decimal(line, camera->pattern_range, 1u);
    mmgr_line_ch(line, '\n');
    mmgr_line_put(line, "    sum of residuals ");
    mmgr_line_decimal_signed(line, first);
    mmgr_line_put(line, " against a spread of sqrt(");
    mmgr_line_decimal(line, expected, 1u);
    mmgr_line_put(line, ")\n    sum of squared residuals ");
    mmgr_line_decimal(line, second, 1u);
    mmgr_line_put(line, " against the law's ");
    mmgr_line_decimal(line, expected, 1u);
    mmgr_line_put(line, " (ratio ");
    sim_fraction_print(line, second, expected, 5u);
    mmgr_line_put(line, ")\n");
    sim_check(results, first_square <= (LATTICE_SIGMAS_SQUARED * expected),
              "the first moment lies within 5 sigma of 0");
    sim_check(results, (LATTICE_SECOND_MOMENT_PARTS * apart) <= expected,
              "the second moment lies within 1% of the law");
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
    const char *out = EMBED_NULL;
    for (int argument = 1; argument + 1 < count; argument += 1)
    {
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = arguments[argument], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = "--out", .ci = EMBED_FALSE))
        {
            out = arguments[argument + 1];
        }
    }

    SimBody body[LATTICE_BODIES];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = body, .bytes = EMBED_SIZEOF(body), .val = 0);
    SimScene scene;
    lattice_scene(&scene, body);
    SimCamera camera;
    lattice_camera(&camera);
    const unsigned long long voxels = sim_scene_voxels(&scene);
    const unsigned long long lanes_count = scene.frames * voxels;
    const unsigned long long truth_words = scene.frames * scene.bodies * SIM_TRUTH_FIELDS;

    unsigned short *lanes = (unsigned short *)platform_cell_taken(
        (unsigned long long)((embed_word)lanes_count * EMBED_SIZEOF(unsigned short)),
        (unsigned int)platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned short *again = (unsigned short *)platform_cell_taken(
        (unsigned long long)((embed_word)lanes_count * EMBED_SIZEOF(unsigned short)),
        (unsigned int)platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *signal =
        (unsigned int *)platform_cell_taken((unsigned long long)((embed_word)lanes_count * EMBED_SIZEOF(unsigned int)),
                                            (unsigned int)platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned long long *truth = (unsigned long long *)platform_cell_taken(
        (unsigned long long)((embed_word)truth_words * EMBED_SIZEOF(unsigned long long)),
        (unsigned int)platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned long long *reference = (unsigned long long *)platform_cell_taken(
        (unsigned long long)((embed_word)truth_words * EMBED_SIZEOF(unsigned long long)),
        (unsigned int)platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned short *device_lanes = EMBED_NULL;
    unsigned int *device_signal = EMBED_NULL;
    int ok = (lanes != EMBED_NULL) && (again != EMBED_NULL) && (signal != EMBED_NULL) && (truth != EMBED_NULL) &&
             (reference != EMBED_NULL);
    sim_check(&results, ok, "host buffers");
    // the lanes and the signal, beside a render. The first render takes the truth and so the most cells
    ok = ok && sim_job_submit(&results, "nbody_lattice", count, arguments,
                              platform_cell_bytes(lanes_count * EMBED_SIZEOF(unsigned short)) +
                                  platform_cell_bytes(lanes_count * EMBED_SIZEOF(unsigned int)) +
                                  sim_render_bytes(&scene, 1));
    ok = ok && sim_status_check(&results,
                                !platform_device_room_taken(lanes_count * EMBED_SIZEOF(unsigned short),
                                                            platform_place_g_program_owner, 1, (void **)&device_lanes),
                                "lanes");
    ok = ok && sim_status_check(&results,
                                !platform_device_room_taken(lanes_count * EMBED_SIZEOF(unsigned int),
                                                            platform_place_g_program_owner, 1, (void **)&device_signal),
                                "signal");

    unsigned long long clipped = 0ULL;
    ok = ok && sim_render(&results, &scene, &camera, device_lanes, device_signal, truth, &clipped);
    ok = ok &&
         sim_status_check(&results,
                          !platform_device_crossed_out(lanes, device_lanes, lanes_count * EMBED_SIZEOF(unsigned short)),
                          "lanes read");
    ok = ok &&
         sim_status_check(&results,
                          !platform_device_crossed_out(signal, device_signal, lanes_count * EMBED_SIZEOF(unsigned int)),
                          "signal read");
    if (ok)
    {
        sim_truth_host(&scene, reference);
        lattice_print_scene(&results, &scene, truth);
        sim_check(&results,
                  EMBED_CALL(memor.cmp, MemoriaCfg, .src = truth, .other = reference,
                             .bytes = (embed_word)truth_words * EMBED_SIZEOF(unsigned long long)) == 0,
                  "every body's device truth equals the host walk of its box");
        unsigned long long signal_differ = 0ULL;
        for (unsigned long long index = 0ULL; index < lanes_count; index += 1ULL)
        {
            const unsigned long long voxel = index % voxels;
            long long place[SIM_AXES];
            // each coordinate is below its extent
            place[0] = (long long)(voxel / (scene.extent[1] * scene.extent[2]));
            place[1] = (long long)((voxel / scene.extent[2]) % scene.extent[1]);
            place[2] = (long long)(voxel % scene.extent[2]);
            signal_differ += (sim_signal(&scene, index / voxels, place) != signal[index]) ? 1ULL : 0ULL;
        }
        mmgr_line_put(&results.line, "  the device signal against the host's at every lane: ");
        mmgr_line_decimal(&results.line, signal_differ, 1u);
        mmgr_line_put(&results.line, " differ\n");
        sim_check(&results, signal_differ == 0ULL, "the device signal equals the host's at every lane");
        sim_check(&results, clipped == 0ULL, "no lane clipped to the u16 range");
        unsigned long long born_seen = 0ULL;
        for (unsigned int index = LATTICE_FOUNDERS; index < scene.bodies; index += 1u)
        {
            born_seen += (truth[((body[index].born * scene.bodies) + index) * SIM_TRUTH_FIELDS] != 0ULL) ? 1ULL : 0ULL;
        }
        sim_check(&results, born_seen == (2ULL * LATTICE_DIVISIONS), "every daughter is in view at its birth");
        lattice_moments(&results, &scene, &camera, lanes, signal);
    }

    SimCamera quiet;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &quiet, .bytes = EMBED_SIZEOF(quiet), .val = 0);
    quiet.gain = 1ULL;
    ok = ok && sim_render(&results, &scene, &quiet, device_lanes, EMBED_NULL, EMBED_NULL, &clipped);
    ok = ok &&
         sim_status_check(&results,
                          !platform_device_crossed_out(again, device_lanes, lanes_count * EMBED_SIZEOF(unsigned short)),
                          "quiet lanes read");
    if (ok)
    {
        unsigned long long quiet_differ = 0ULL;
        for (unsigned long long index = 0ULL; index < lanes_count; index += 1ULL)
        {
            quiet_differ += (again[index] != signal[index]) ? 1ULL : 0ULL;
        }
        sim_check(&results, quiet_differ == 0ULL, "a noiseless camera renders the signal exactly");
    }
    ok = ok && sim_render(&results, &scene, &camera, device_lanes, EMBED_NULL, EMBED_NULL, &clipped);
    ok = ok &&
         sim_status_check(&results,
                          !platform_device_crossed_out(again, device_lanes, lanes_count * EMBED_SIZEOF(unsigned short)),
                          "second render read");
    if (ok)
    {
        sim_check(&results,
                  EMBED_CALL(memor.cmp, MemoriaCfg, .src = lanes, .other = again,
                             .bytes = (embed_word)lanes_count * EMBED_SIZEOF(unsigned short)) == 0,
                  "a second render of the same key is identical");
    }
    if (ok && (out != EMBED_NULL))
    {
        char path[1024];
        VerbaLinea name;
        name.out = path;
        name.capacity = EMBED_SIZEOF(path);
        name.at = 0ULL;
        mmgr_line_put(&name, out);
        mmgr_line_put(&name, "/lattice.npy");
        mmgr_line_finish(&name);
        sim_check(&results, lattice_write_npy(path, &scene, lanes), "lattice.npy written");
        name.at = 0ULL;
        mmgr_line_put(&name, out);
        mmgr_line_put(&name, "/truth.tsv");
        mmgr_line_finish(&name);
        sim_check(&results, lattice_write_truth(path, &scene, truth), "truth.tsv written");
        mmgr_line_put(&results.line, "  wrote lattice.npy and truth.tsv to ");
        mmgr_line_put(&results.line, out);
        mmgr_line_ch(&results.line, '\n');
    }

    platform_device_given(device_signal, platform_place_g_program_owner);
    platform_device_given(device_lanes, platform_place_g_program_owner);
    platform_cell_released(reference, (unsigned int)platform_place_g_program_owner);
    platform_cell_released(truth, (unsigned int)platform_place_g_program_owner);
    platform_cell_released(signal, (unsigned int)platform_place_g_program_owner);
    platform_cell_released(again, (unsigned int)platform_place_g_program_owner);
    platform_cell_released(lanes, (unsigned int)platform_place_g_program_owner);
    return sim_close(&results, "nbody lattice");
}
