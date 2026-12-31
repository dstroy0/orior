// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
#include "base/error_frame/error_note.h"
#include "codecs/kcr/compression.h"
#include "codecs/obsignatio/obsignatio.h"
#include "codecs/tower/tower_device.h"
#include "../../../../includes/compute/instrument/noise_detector/noise_detector.h"
#include "compute/tessera/tessera.h"
#include "platform/platform.h"
#include "../../../../src/cu/engine/analysis/cycle/cycle.h"
#include "../../../../src/cu/engine/analysis/residual_survey/residual_survey.h"
#include "../../../../src/cu/engine/analysis/shift_agreement/shift_agreement.h"
#include "../../../../src/cu/engine/analysis/tower/tower.h"
#include "../../../../src/cu/engine/engine.h"
#include "../../../../src/cu/engine/nbody/contact_side/contact_side.h"
#include "../../../../src/cu/engine/nbody/division/division.h"
#include "../../../../src/cu/engine/nbody/fingerprint/fingerprint.h"
#include "../../../../src/cu/engine/nbody/flatten/flatten.h"
#include "../../../../src/cu/engine/nbody/print_pair/print_pair.h"
#include "../../../../src/cu/engine/nbody/velocity/velocity.h"
#include "../../../../src/cu/engine/runtime/schedule/schedule.h"
#include "crc.h"
#include "embed_types.h"
#include "faces.h"
#include "link_objects.h"
#include "output.h"
#include "run_cfg.h"
#include "run_log.h"
#include "scan.h"
#include "score_sample.h"
#include "sort.h"
#include "track.h"

#include "platform/platform_device.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

static unsigned int s_ingest = 0u;

typedef enum
{
    RUN_SCHEDULE = 0,
    RUN_IAPX_PROVE = 1,
    RUN_ENTROPY = 2,
    RUN_FLOOR = 3,
    RUN_FLATTEN = 4,
    RUN_TRACK = 5,
    RUN_FINGERPRINT = 6,
    RUN_SCAN = 7,
    RUN_FLICKER = 8,
    RUN_LINES = 9,
    RUN_NEIGHBORS = 10,
    RUN_CLIPS = 11,
    RUN_PIXELS = 12,
    RUN_MOMENTS = 13,
    RUN_SORT = 14,
    RUN_OUTPUT = 15,
    RUN_FACES = 16,
    RUN_PARTS = 17
} RunPart;

static const char *const RUN_PART_NAMES[RUN_PARTS] = {
    "schedule", "iapx-prove", "entropy", "floor",  "flatten", "track", "fingerprint", "scan", "flicker",
    "lines",    "neighbors",  "clips",   "pixels", "moments", "sort",  "output",      "faces"};

// A host part allocates nothing on the device and requests no job from the daemon. The output reads .points and .links
// and writes rows. The faces read .points, .drift, .shape and .links, and write the .faces of each sample
static int run_part_host(RunPart part)
{
    return (part == RUN_OUTPUT) || (part == RUN_FACES);
}

// The parse refuses a part that the command line names twice. It adds the floor that the .cfg sets only where the
// command line does not name it. The parts are distinct, RUN_PARTS at max
static RunPart s_parts[RUN_PARTS];

static unsigned int s_part_count = 0u;

// What the noise of this set of data reads by (compression_table.md). Its transfer curves give a gain of at max 1.162
// and a read variance near 2.5. A still voxel then stays under 0.6 of the bound of a quiet one at every level. The
// curves fit from the mean 40 to below 200
static const NoiseSettings TRACK_NOISE_SETTINGS = {4ULL, 32ULL, 4ULL, 40u, 200u};

// The loader of the noise detector: the crystal of a sample from the set, its root taken and set aside. The crystal
// reader takes each volume for the owner of the program. Each set of the detector takes its cells for that owner, and
// gives the volume back to it.
static long track_noise_load(const char *set, const char *sample, unsigned long long extent[4], unsigned short **volume,
                             EngineError *error)
{
    EngineSignum root;
    return engine_iapx_load(set, sample, extent, volume, &root, EMBED_NULL, error);
}

static int run_part_named(const char *name, RunPart *part)
{
    for (unsigned int each = 0u; each < RUN_PARTS; each += 1u)
    {
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = RUN_PART_NAMES[each], .ci = EMBED_FALSE))
        {
            *part = (RunPart)each;
            return 1;
        }
    }
    return 0;
}

#define RUN_JOB_GRACE_MICROSECONDS 2000000ULL
#define RUN_JOB_SWEEP_MICROSECONDS 20000ULL

static unsigned int s_override = 0u;

// `declared` is what the job needs of the pool. `total` is the bytes that the process already had on the device as it
// requested, its pool and its context among them. The daemon measured them and reported them on admission
typedef struct
{
    TesseraClient *client;
    TesseraTicket ticket;
    unsigned long long declared;
    unsigned long long total;
} RunJob;

// What a job takes on the device: the lift or the lower of a lattice (`tower`), and the lanes that a lower compares
// (`compared`). Then the views of the flatten (`flatten`), the views of the scan (`scan`), and the gate (`gate`)
typedef struct
{
    int tower;
    int compared;
    int flatten;
    int scan;
    int gate;
} RunPartCells;

static const RunPartCells RUN_INGEST_CELLS = {1, 1, 0, 0, 0};

// The cells of a part. iapx-prove lowers every lattice and compares it. Schedule reads only the heads, fingerprint only
// flattened.iapx, and the sort only .points and .drift. Those three lower no lattice. The sort alone gates its frame
// pairs
static RunPartCells run_part_cells(RunPart part)
{
    const RunPartCells cells = {(part != RUN_SCHEDULE) && (part != RUN_FINGERPRINT) && (part != RUN_SORT),
                                part == RUN_IAPX_PROVE, part == RUN_FLATTEN, part == RUN_SCAN, part == RUN_SORT};
    return cells;
}

// The bytes that a job needs on the device, 0 where the call could not read them. `said` is 1 to say the reason and the
// parts of the sum
static unsigned long long run_job_declared(const RunInputs *inputs, const char *name, RunPartCells cells, int said)
{
    // The flatten and the scan count their own bytes, the load of their largest lattice among them. Each other part
    // counts the load of the largest lattice. A part that gates also counts the pool of the gate for the max points a
    // frame over the samples' .points
    if ((cells.flatten != 0) || (cells.scan != 0))
    {
        EngineError error;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
        FlattenSetRequest flatten;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &flatten, .bytes = EMBED_SIZEOF(flatten), .val = 0);
        flatten.set = inputs->set;
        flatten.names = inputs->samples;
        flatten.count = inputs->count;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = flatten.smooth_orders, .src = SMOOTH_ORDERS,
                   .bytes = EMBED_SIZEOF(flatten.smooth_orders));
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = flatten.background_orders, .src = BACKGROUND_ORDERS,
                   .bytes = EMBED_SIZEOF(flatten.background_orders));
        flatten.error = &error;
        ScanRequest scan;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &scan, .bytes = EMBED_SIZEOF(scan), .val = 0);
        scan.set = inputs->set;
        scan.samples = inputs->samples;
        scan.count = inputs->count;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = scan.smooth_orders, .src = SMOOTH_ORDERS,
                   .bytes = EMBED_SIZEOF(scan.smooth_orders));
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = scan.background_orders, .src = BACKGROUND_ORDERS,
                   .bytes = EMBED_SIZEOF(scan.background_orders));
        scan.error = &error;
        return (cells.flatten != 0) ? flatten_set_bytes(&flatten) : scan_set_bytes(&scan);
    }
    unsigned long long max = 0ULL;
    for (unsigned int at = 0u; at < inputs->count; at += 1u)
    {
        EngineError error;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
        unsigned long long lanes = 0ULL;
        unsigned long long extent[4] = {0ULL, 0ULL, 0ULL, 0ULL};
        if (s_ingest != 0u)
        {
            if (engine_source_lanes(inputs->source, inputs->samples[at], &lanes, &error) != 0L)
            {
                if (said != 0)
                {
                    EngineNote engine_note;
                    engine_note_begun(&engine_note);
                    mmgr_line_put(&engine_note.line, "  tessera: ");
                    mmgr_line_put(&engine_note.line, name);
                    mmgr_line_put(&engine_note.line, ": the source of ");
                    mmgr_line_put(&engine_note.line, inputs->samples[at]);
                    mmgr_line_put(&engine_note.line, " could not be described");
                    mmgr_line_ch(&engine_note.line, '\n');
                    engine_note_written(&engine_note);
                }
                return 0ULL;
            }
        }
        else if (engine_iapx_head(inputs->set, inputs->samples[at], extent, &error) == 0L)
        {
            lanes = extent[0] * extent[1] * extent[2] * extent[3];
        }
        max = (lanes > max) ? lanes : max;
    }
    const unsigned long long lattice_bytes = (cells.tower != 0) ? tower_job_bytes(max, cells.compared) : 0ULL;
    unsigned int points = 0u;
    if ((cells.gate != 0) && (sort_points_max(inputs->set, inputs->samples, inputs->count, &points) == 0))
    {
        if (said != 0)
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  tessera: ");
            mmgr_line_put(&engine_note.line, name);
            mmgr_line_put(&engine_note.line, ": the max points a frame could not be read");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 0ULL;
    }
    const unsigned long long gated = (cells.gate != 0) ? sort_reserve_bytes(points) : 0ULL;
    if ((said != 0) && (cells.gate != 0))
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  tessera: ");
        mmgr_line_put(output_line, name);
        mmgr_line_put(output_line, " declares ");
        mmgr_line_decimal(output_line, lattice_bytes + gated, 1u);
        mmgr_line_put(output_line, " bytes: ");
        mmgr_line_decimal(output_line, lattice_bytes, 1u);
        mmgr_line_put(output_line, " for its lattice and tower, ");
        mmgr_line_decimal(output_line, gated, 1u);
        mmgr_line_put(output_line, " the gate allocates for ");
        mmgr_line_decimal(output_line, points, 1u);
        mmgr_line_put(output_line, " points a frame");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    // a part that takes nothing on the device still asks for the cell of a word, and 0 stays the answer of a failure
    const unsigned long long needed = lattice_bytes + gated;
    return (needed != 0ULL) ? needed : platform_cell_bytes(EMBED_SIZEOF(unsigned int));
}

// The bytes of the pool of the device, which the process takes once, before its first job
static unsigned long long s_run_pool = 0ULL;

// The pool of the device sized for the run, and taken: the default bytes and the largest declaration of the jobs. The
// default holds what no declaration counts, the stream and the seal among them. A part can read a file that an earlier
// part writes, and such a part declares nothing here. 1, or 0 where the device cannot meet the pool
static int run_pool_taken(const RunInputs *inputs)
{
    unsigned long long largest = 0ULL;
    const unsigned int jobs = (s_ingest != 0u) ? 1u : s_part_count;
    for (unsigned int at = 0u; at < jobs; at += 1u)
    {
        if ((s_ingest == 0u) && (run_part_host(s_parts[at]) != 0))
        {
            continue;
        }
        const RunPartCells cells = (s_ingest != 0u) ? RUN_INGEST_CELLS : run_part_cells(s_parts[at]);
        const unsigned long long declared = run_job_declared(inputs, "pool", cells, 0);
        largest = (declared > largest) ? declared : largest;
    }
    s_run_pool = PLATFORM_DEVICE_POOL_BYTES + largest;
    return platform_device_pool_declared(s_run_pool) && platform_device_storage_taken();
}

static int run_job_submit(const char *name, const TreeRules *rules, const RunInputs *inputs, RunPartCells cells,
                          RunJob *job)
{
    // every part is one job on the device's tessera daemon, keyed by the part and the whole effective request
    EMBED_CALL(memor.set, MemoriaCfg, .dst = job, .bytes = EMBED_SIZEOF(*job), .val = 0);
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    int device = 0;
    PlatformDeviceIdentity properties;
    if (!platform_device_identity_read(&properties))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  tessera: ");
            mmgr_line_put(&engine_note.line, name);
            mmgr_line_put(&engine_note.line, ": the device did not answer who it is");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 0;
    }
    TesseraJobSubmit submit;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &submit, .bytes = EMBED_SIZEOF(submit), .val = 0);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = submit.device, .src = properties.uuid, .bytes = TESSERA_DEVICE_BYTES);
#if defined(_WIN32)
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &submit.luid, .src = properties.luid, .bytes = EMBED_SIZEOF(submit.luid));
#endif
    const embed_word named =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR) + 1u;
    const embed_word request_bytes = named + rules->cfg_length;
    unsigned char *const request =
        (unsigned char *)platform_cell_taken(request_bytes, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (request == EMBED_NULL)
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = request, .src = name, .bytes = named);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = request + named, .src = rules->cfg_text, .bytes = rules->cfg_length);
    const ObsignatioSignumRequest signum = {
        request, request_bytes, EMBED_NULL, OBSIGNATIO_MODE_HASH, submit.signum.bytes, ENGINE_SIGNUM_BYTES, &error};
    const long hashed = obsignatio_signum(&signum);
    platform_cell_released(request, platform_place_g_program_owner);
    job->declared = run_job_declared(inputs, name, cells, 1);
    if ((hashed != 0L) || (job->declared == 0ULL))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  tessera: ");
            mmgr_line_put(&engine_note.line, name);
            mmgr_line_put(&engine_note.line, ": no job could be requested (signum or declaration)");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 0;
    }
    if (job->declared > s_run_pool)
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "  tessera: ");
        mmgr_line_put(&engine_note.line, name);
        mmgr_line_put(&engine_note.line, " needs ");
        mmgr_line_decimal(&engine_note.line, job->declared, 1u);
        mmgr_line_put(&engine_note.line, " bytes on the device, and the pool of the run holds ");
        mmgr_line_decimal(&engine_note.line, s_run_pool, 1u);
        mmgr_line_put(&engine_note.line, ". Run it again from this part");
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
        return 0;
    }
    // the process already holds its pool. The job thus asks for no bytes past what the daemon measures
    submit.declared = 0ULL;
    submit.grace_microseconds = RUN_JOB_GRACE_MICROSECONDS;
    submit.sweep_microseconds = RUN_JOB_SWEEP_MICROSECONDS;
    submit.error = &error;
    if (tessera_job_submit(&submit, &job->client, &job->ticket) != 0L)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  tessera: ");
            mmgr_line_put(&engine_note.line, name);
            mmgr_line_put(&engine_note.line, ": the system's tessera daemon did not take the job");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 0;
    }
    if (job->ticket.over_budget != 0u)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  tessera: ");
            mmgr_line_put(output_line, name);
            mmgr_line_put(output_line, " declares ");
            mmgr_line_decimal(output_line, job->declared, 1u);
            mmgr_line_put(output_line, " bytes over its tracked peak of ");
            mmgr_line_decimal(output_line, job->ticket.last_peak, 1u);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        const long answered = (s_override != 0u) ? tessera_job_override(job->client, &job->ticket, &error)
                                                 : tessera_job_wait(job->client, &job->ticket, &error);
        if ((answered != 0L) || (job->ticket.lost != 0u))
        {
            {
                EngineNote engine_note;
                engine_note_begun(&engine_note);
                mmgr_line_put(&engine_note.line, "  tessera: ");
                mmgr_line_put(&engine_note.line, name);
                mmgr_line_put(
                    &engine_note.line,
                    " was reserved past its grace time and lost; --override admits it on its declaration (ticket in ");
                mmgr_line_put(&engine_note.line, job->ticket.lost_path);
                mmgr_line_put(&engine_note.line, ")");
                mmgr_line_ch(&engine_note.line, '\n');
                engine_note_written(&engine_note);
            }
            if (answered == 0L)
            {
                tessera_job_precalc_saved(job->client, &error);
            }
            job->client = EMBED_NULL;
            return 0;
        }
    }
    job->total = job->ticket.located;
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  tessera: ");
        mmgr_line_put(output_line, name);
        mmgr_line_put(output_line, " admitted, ");
        mmgr_line_decimal(output_line, job->ticket.granted, 1u);
        mmgr_line_put(output_line, " bytes reserved; the ");
        mmgr_line_decimal(output_line, job->declared, 1u);
        mmgr_line_put(output_line, " bytes it needs are in the ");
        mmgr_line_decimal(output_line, job->ticket.located, 1u);
        mmgr_line_put(output_line, " its process occupied as it requested");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return 1;
}

static void run_job_release(const char *name, RunJob *job)
{
    // the cells that the part keeps go with its job, and the next part finds the pool empty
    sort_release();
    scan_release();
    engine_resident_release();
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    if ((job->client == EMBED_NULL) || (tessera_job_release(job->client, &job->ticket, &error) != 0L))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  tessera: ");
            mmgr_line_put(&engine_note.line, name);
            mmgr_line_put(&engine_note.line, " did not release");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return;
    }
    job->client = EMBED_NULL;
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  tessera: ");
        mmgr_line_put(output_line, name);
        mmgr_line_put(output_line, " released, peak ");
        mmgr_line_decimal(output_line, job->ticket.last_peak, 1u);
        mmgr_line_put(output_line, " bytes");
        mmgr_line_put(output_line, (job->ticket.last_peak > job->total) ? ", more than it held as it requested" : "");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
}

static int run_part_named_already(RunPart part)
{
    for (unsigned int each = 0u; each < s_part_count; each += 1u)
    {
        if (s_parts[each] == part)
        {
            return 1;
        }
    }
    return 0;
}

#define RUN_VOCABULARY_STEPS 12u

#define RUN_VOCABULARY_OUTPUTS 3u

static const EngineRecordStep RUN_VOCABULARY_PROGRAM[RUN_VOCABULARY_STEPS] = {
    {ENGINE_RECORD_FIELD, MAX_TREE_FIELD_MASS, 0u, 0u},
    {ENGINE_RECORD_FIELD, MAX_TREE_FIELD_SUM_Z, 0u, 0u},
    {ENGINE_RECORD_FIELD, MAX_TREE_FIELD_SUM_Y, 0u, 0u},
    {ENGINE_RECORD_FIELD, MAX_TREE_FIELD_MOMENT_ZY, 0u, 0u},
    {ENGINE_RECORD_PRODUCT, 0u, 3u, 0u},
    {ENGINE_RECORD_PRODUCT, 1u, 2u, 0u},
    {ENGINE_RECORD_DIFFERENCE, 4u, 5u, 0u},
    {ENGINE_RECORD_CONSTANT, 0u, 0u, 0u},
    {ENGINE_RECORD_ABSOLUTE, 6u, 0u, 0u},
    {ENGINE_RECORD_COMPARE, 6u, 7u, 0u},
    {ENGINE_RECORD_COMPARE, 8u, 6u, 0u},
    {ENGINE_RECORD_COMPARE, 6u, 8u, 0u}};

static const unsigned int RUN_VOCABULARY_OUTPUT[RUN_VOCABULARY_OUTPUTS] = {9u, 10u, 11u};

static_assert(PRINT_PAIR_BANDS == FINGERPRINT_OUTPUTS,
              "track_driver: the pair program reads every band the print writes");

typedef struct
{
    unsigned int offset[FINGERPRINT_OUTPUTS];
    unsigned int bits[FINGERPRINT_OUTPUTS];
    unsigned int limbs;
} RunPrintFields;

static void run_print_request(const RunInputs *inputs, FingerprintRequest *print)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = print, .bytes = EMBED_SIZEOF(*print), .val = 0);
    print->mass_field = MAX_TREE_FIELD_MASS;
    for (unsigned int axis = 0u; axis < 3u; axis += 1u)
    {
        print->sum_field[axis] = MAX_TREE_FIELD_SUM_Z + axis;
        print->voxel_pm[axis] = inputs->voxel_pm[axis];
    }
    for (unsigned int moment = 0u; moment < FINGERPRINT_MOMENTS; moment += 1u)
    {
        print->moment_field[moment] = MAX_TREE_FIELD_MOMENT_ZZ + moment;
    }
}

static int run_pair_request(const RunPrintFields *fields, EngineRecordStep program[PRINT_PAIR_STEPS],
                            unsigned int outputs[PRINT_PAIR_OUTPUTS], EngineRecordRequest *encode_request)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = encode_request, .bytes = EMBED_SIZEOF(*encode_request), .val = 0);
    encode_request->steps = program;
    encode_request->count = PRINT_PAIR_STEPS;
    encode_request->field_bits = fields->bits;
    encode_request->field_offset = fields->offset;
    encode_request->fields = PRINT_PAIR_BANDS;
    encode_request->in_limbs[0] = fields->limbs;
    encode_request->in_limbs[1] = fields->limbs;
    encode_request->members = 2u;
    encode_request->outputs = outputs;
    encode_request->output_count = PRINT_PAIR_OUTPUTS;
    return print_pair_program(program, outputs) != PRINT_PAIR_ERROR;
}

static long run_pair_encode(const RunPrintFields *fields, CycleRecord **record, EngineError *error)
{
    EngineRecordStep program[PRINT_PAIR_STEPS];
    unsigned int outputs[PRINT_PAIR_OUTPUTS];
    EngineRecordRequest encode_request;
    *record = EMBED_NULL;
    const long out_bits = (run_pair_request(fields, program, outputs, &encode_request) == 0)
                              ? ENGINE_ERROR
                              : engine_record_encode(&encode_request, record, error);
    return ((out_bits == ENGINE_ERROR) || (cycle_record_out_limbs(*record) != 1u)) ? ENGINE_ERROR : out_bits;
}

static int run_pair_proof(const FlattenResident *flattened, const unsigned int *prints, const RunPrintFields *fields)
{
    CycleRecord *record = EMBED_NULL;
    const embed_word lanes = (embed_word)flattened->bodies;
    unsigned int *const index = (unsigned int *)platform_cell_taken(
        (2u * lanes + 1u) * EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const weight = (unsigned int *)platform_cell_taken(
        (2u * lanes + 1u) * EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    int ok = (run_pair_encode(fields, &record, &error) != ENGINE_ERROR) && (index != EMBED_NULL) &&
             (weight != EMBED_NULL) && (flattened->bodies <= 0xFFFFFFFFULL);
    for (embed_word lane_index = 0u; ok && (lane_index < lanes); lane_index += 1u)
    {
        index[2u * lane_index] = (unsigned int)lane_index;
        index[(2u * lane_index) + 1u] = (unsigned int)lane_index;
    }
    unsigned long long sweep = 0ULL;
    const EngineRecordSweep itself = {
        record, {prints, prints}, {flattened->bodies, flattened->bodies}, index, flattened->bodies, weight, &sweep,
        &error};
    ok = ok && (engine_record_sweep(&itself) == (long)flattened->bodies);
    unsigned long long short_of_ceiling = 0ULL;
    for (embed_word lane_index = 0u; ok && (lane_index < lanes); lane_index += 1u)
    {
        short_of_ceiling += ((unsigned long long)weight[lane_index] != PRINT_PAIR_CEILING) ? 1ULL : 0ULL;
    }
    for (embed_word lane_index = 0u; ok && (lane_index < lanes); lane_index += 1u)
    {
        index[(2u * lane_index) + 1u] = (unsigned int)(lanes - 1u - lane_index);
    }
    unsigned int *const host =
        ok ? (unsigned int *)platform_cell_taken((lanes + 1u) * EMBED_SIZEOF(unsigned int),
                                                 platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
           : EMBED_NULL;
    EngineRecordStep program[PRINT_PAIR_STEPS];
    unsigned int outputs[PRINT_PAIR_OUTPUTS];
    EngineRecordRequest encode_request;
    ok = ok && (run_pair_request(fields, program, outputs, &encode_request) != 0);
    unsigned long long across_sweep = 0ULL;
    const EngineRecordSweep across = {record,
                                      {prints, prints},
                                      {flattened->bodies, flattened->bodies},
                                      index,
                                      flattened->bodies,
                                      weight,
                                      &across_sweep,
                                      &error};
    const EngineRecordSweep across_host = {EMBED_NULL,
                                           {prints, prints},
                                           {flattened->bodies, flattened->bodies},
                                           index,
                                           flattened->bodies,
                                           host,
                                           EMBED_NULL,
                                           &error};
    ok = ok && (host != EMBED_NULL) && (engine_record_sweep(&across) == (long)flattened->bodies) &&
         (engine_record_host(&encode_request, &across_host) == (long)flattened->bodies);
    unsigned long long differ = 0ULL;
    unsigned long long lightest = PRINT_PAIR_CEILING;
    for (embed_word lane_index = 0u; ok && (lane_index < lanes); lane_index += 1u)
    {
        differ += (weight[lane_index] != host[lane_index]) ? 1ULL : 0ULL;
        lightest =
            ((unsigned long long)weight[lane_index] < lightest) ? (unsigned long long)weight[lane_index] : lightest;
    }
    if (ok)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  print pairs: every body against itself weighs the ceiling ");
        mmgr_line_decimal(output_line, PRINT_PAIR_CEILING, 1u);
        mmgr_line_put(output_line, ", ");
        mmgr_line_decimal(output_line, short_of_ceiling, 1u);
        mmgr_line_put(output_line, " short of it, in ");
        mmgr_line_decimal(output_line, sweep, 1u);
        mmgr_line_put(output_line, " us; against the body across from it ");
        mmgr_line_decimal(output_line, across_sweep, 1u);
        mmgr_line_put(output_line, " us, lightest ");
        mmgr_line_decimal(output_line, lightest, 1u);
        mmgr_line_put(output_line, ", ");
        mmgr_line_decimal(output_line, differ, 1u);
        mmgr_line_put(output_line, " differ from the host");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    else
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  run fingerprint: the print pairs errored");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        track_error_report("print pairs", &error);
    }
    platform_cell_released(index, platform_place_g_program_owner);
    platform_cell_released(weight, platform_place_g_program_owner);
    platform_cell_released(host, platform_place_g_program_owner);
    cycle_record_release(record);
    return (ok && (short_of_ceiling == 0ULL) && (differ == 0ULL)) ? 0 : 1;
}

#define RUN_STEER_STEPS 7u

static int run_steer_proof(const FlattenResident *flattened, const unsigned int *prints, const RunPrintFields *fields)
{
    unsigned int bits[MAX_TREE_FIELDS + FINGERPRINT_OUTPUTS];
    unsigned int offset[MAX_TREE_FIELDS + FINGERPRINT_OUTPUTS];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = bits, .src = flattened->layout.bits,
               .bytes = MAX_TREE_FIELDS * EMBED_SIZEOF(unsigned int));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = offset, .src = flattened->layout.offset,
               .bytes = MAX_TREE_FIELDS * EMBED_SIZEOF(unsigned int));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &bits[MAX_TREE_FIELDS], .src = fields->bits,
               .bytes = FINGERPRINT_OUTPUTS * EMBED_SIZEOF(unsigned int));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &offset[MAX_TREE_FIELDS], .src = fields->offset,
               .bytes = FINGERPRINT_OUTPUTS * EMBED_SIZEOF(unsigned int));
    const EngineRecordStep program[RUN_STEER_STEPS] = {{ENGINE_RECORD_FIELD, MAX_TREE_FIELD_MASS, 0u, 0u},
                                                       {ENGINE_RECORD_CONSTANT, 1u, 0u, 0u},
                                                       {ENGINE_RECORD_LADDER, 0u, 1u, 0u},
                                                       {ENGINE_RECORD_FIELD_SIGNED, MAX_TREE_FIELDS, 0u, 1u},
                                                       {ENGINE_RECORD_COMPARE, 2u, 3u, 0u},
                                                       {ENGINE_RECORD_ABSOLUTE, 4u, 0u, 0u},
                                                       {ENGINE_RECORD_DIFFERENCE, 1u, 5u, 0u}};
    const unsigned int output = RUN_STEER_STEPS - 1u;
    const EngineRecordRequest encode_request = {program,
                                                RUN_STEER_STEPS,
                                                bits,
                                                offset,
                                                MAX_TREE_FIELDS + FINGERPRINT_OUTPUTS,
                                                {flattened->layout.limbs, fields->limbs},
                                                2u,
                                                &output,
                                                1u};
    CycleRecord *record = EMBED_NULL;
    const embed_word lanes = (embed_word)flattened->bodies;
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    int ok = (engine_record_encode(&encode_request, &record, &error) != ENGINE_ERROR) &&
             (cycle_record_out_limbs(record) == 1u);
    unsigned int *const verdict =
        ok ? (unsigned int *)platform_cell_taken((lanes + 1u) * EMBED_SIZEOF(unsigned int),
                                                 platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
           : EMBED_NULL;
    unsigned int *const host =
        ok ? (unsigned int *)platform_cell_taken((lanes + 1u) * EMBED_SIZEOF(unsigned int),
                                                 platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
           : EMBED_NULL;
    unsigned long long sweep = 0ULL;
    const EngineRecordSweep run = {record,
                                   {flattened->magnitudes, prints},
                                   {flattened->bodies, flattened->bodies},
                                   EMBED_NULL,
                                   flattened->bodies,
                                   verdict,
                                   &sweep,
                                   &error};
    const EngineRecordSweep host_run = {EMBED_NULL,
                                        {flattened->magnitudes, prints},
                                        {flattened->bodies, flattened->bodies},
                                        EMBED_NULL,
                                        flattened->bodies,
                                        host,
                                        EMBED_NULL,
                                        &error};
    ok = ok && (verdict != EMBED_NULL) && (host != EMBED_NULL) &&
         (engine_record_sweep(&run) == (long)flattened->bodies) &&
         (engine_record_host(&encode_request, &host_run) == (long)flattened->bodies);
    unsigned long long truthy = 0ULL;
    unsigned long long differ = 0ULL;
    for (embed_word lane_index = 0u; ok && (lane_index < lanes); lane_index += 1u)
    {
        truthy += (verdict[lane_index] != 0u) ? 1ULL : 0ULL;
        differ += (verdict[lane_index] != host[lane_index]) ? 1ULL : 0ULL;
    }
    if (ok)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(
            output_line,
            "  the body beside its own print, no index: the mass band read again agrees with the print's on ");
        mmgr_line_decimal(output_line, truthy, 1u);
        mmgr_line_put(output_line, " of ");
        mmgr_line_decimal(output_line, flattened->bodies, 1u);
        mmgr_line_put(output_line, " bodies, truthy; the sweep ");
        mmgr_line_decimal(output_line, sweep, 1u);
        mmgr_line_put(output_line, " us; ");
        mmgr_line_decimal(output_line, differ, 1u);
        mmgr_line_put(output_line, " differ from the host");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    else
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  run fingerprint: the body beside its print errored");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        track_error_report("body beside its print", &error);
    }
    platform_cell_released(verdict, platform_place_g_program_owner);
    platform_cell_released(host, platform_place_g_program_owner);
    cycle_record_release(record);
    return (ok && (truthy == flattened->bodies) && (differ == 0ULL)) ? 0 : 1;
}

static int run_vocabulary_proof(const FlattenResident *flattened, const unsigned int *prints,
                                const RunPrintFields *fields)
{
    const unsigned int print_limbs = fields->limbs;
    CycleRecord *record = EMBED_NULL;
    const EngineRecordRequest encode_request = {RUN_VOCABULARY_PROGRAM,
                                                RUN_VOCABULARY_STEPS,
                                                flattened->layout.bits,
                                                flattened->layout.offset,
                                                MAX_TREE_FIELDS,
                                                {flattened->layout.limbs},
                                                1u,
                                                RUN_VOCABULARY_OUTPUT,
                                                RUN_VOCABULARY_OUTPUTS};
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    if (engine_record_encode(&encode_request, &record, &error) == ENGINE_ERROR)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  run fingerprint: absolute and compare did not encode");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        track_error_report("absolute and compare", &error);
        return 1;
    }
    const unsigned int out_limbs = cycle_record_out_limbs(record);
    const embed_word words = (embed_word)flattened->bodies * out_limbs;
    unsigned int *const device = (unsigned int *)platform_cell_taken(
        (words + 1u) * EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const host = (unsigned int *)platform_cell_taken(
        (words + 1u) * EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned long long sweep = 0ULL;
    const EngineRecordSweep run = {
        record, {flattened->magnitudes}, {flattened->bodies}, EMBED_NULL, flattened->bodies, device, &sweep, &error};
    const EngineRecordSweep host_run = {
        EMBED_NULL, {flattened->magnitudes}, {flattened->bodies}, EMBED_NULL, flattened->bodies, host, EMBED_NULL,
        &error};
    const int ok = (device != EMBED_NULL) && (host != EMBED_NULL) &&
                   (engine_record_sweep(&run) == (long)flattened->bodies) &&
                   (engine_record_host(&encode_request, &host_run) == (long)flattened->bodies);
    const unsigned int band_offset = fields->offset[1u + MAX_TREE_FIELD_MOMENT_ZY];
    const unsigned int band_bits = fields->bits[1u + MAX_TREE_FIELD_MOMENT_ZY];
    unsigned long long order[3] = {0ULL, 0ULL, 0ULL};
    unsigned long long broken = 0ULL;
    unsigned long long against_print = 0ULL;
    unsigned long long differ = 0ULL;
    for (unsigned long long body = 0ULL; ok && (body < flattened->bodies); body += 1ULL)
    {
        const unsigned int *const lane_index = &device[body * out_limbs];
        const int sign = engine_packed_signed(lane_index, 0u, 2u);
        const int above = engine_packed_signed(lane_index, 2u, 2u);
        const int below = engine_packed_signed(lane_index, 4u, 2u);
        const int band = engine_packed_signed(&prints[body * print_limbs], band_offset, band_bits);
        order[sign + 1] += 1ULL;
        broken += ((above != ((sign < 0) ? 1 : 0)) || (below != -above)) ? 1ULL : 0ULL;
        against_print += ((band != 0) && (((band < 0) ? -1 : 1) != sign)) ? 1ULL : 0ULL;
        differ += (EMBED_CALL(memor.cmp, MemoriaCfg, .src = lane_index, .other = &host[body * out_limbs],
                              .bytes = out_limbs * EMBED_SIZEOF(unsigned int)) != 0)
                      ? 1ULL
                      : 0ULL;
    }
    if (ok)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  absolute and compare on K_zy of ");
        mmgr_line_decimal(output_line, flattened->bodies, 1u);
        mmgr_line_put(output_line, " bodies: ");
        mmgr_line_decimal(output_line, order[0], 1u);
        mmgr_line_put(output_line, " below zero, ");
        mmgr_line_decimal(output_line, order[1], 1u);
        mmgr_line_put(output_line, " at zero, ");
        mmgr_line_decimal(output_line, order[2], 1u);
        mmgr_line_put(output_line, " above; the sweep ");
        mmgr_line_decimal(output_line, sweep, 1u);
        mmgr_line_put(output_line, " us; ");
        mmgr_line_decimal(output_line, broken, 1u);
        mmgr_line_put(output_line, " break |K| against K, ");
        mmgr_line_decimal(output_line, against_print, 1u);
        mmgr_line_put(output_line, " disagree with the print's band, ");
        mmgr_line_decimal(output_line, differ, 1u);
        mmgr_line_put(output_line, " differ from the host");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    else
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  run fingerprint: absolute and compare errored");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        track_error_report("absolute and compare", &error);
    }
    platform_cell_released(device, platform_place_g_program_owner);
    platform_cell_released(host, platform_place_g_program_owner);
    cycle_record_release(record);
    return (ok && (broken == 0ULL) && (against_print == 0ULL) && (differ == 0ULL)) ? 0 : 1;
}

static int run_fingerprint(const RunInputs *inputs)
{
    FlattenResident flattened;
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    if (flatten_read(inputs->set, &flattened, &error) == 0)
    {
        track_error_report("run fingerprint: flattened.iapx", &error);
        return 1;
    }
    FingerprintRequest print;
    run_print_request(inputs, &print);
    EngineRecordStep program[FINGERPRINT_STEPS];
    unsigned int outputs[FINGERPRINT_OUTPUTS];
    CycleRecord *record = EMBED_NULL;
    RunPrintFields fields;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &fields, .bytes = EMBED_SIZEOF(fields), .val = 0);
    const EngineRecordRequest encode_request = {program,
                                                FINGERPRINT_STEPS,
                                                flattened.layout.bits,
                                                flattened.layout.offset,
                                                MAX_TREE_FIELDS,
                                                {flattened.layout.limbs},
                                                1u,
                                                outputs,
                                                FINGERPRINT_OUTPUTS,
                                                fields.offset,
                                                fields.bits};
    const long out_bits = (fingerprint_program(&print, program, outputs) == FINGERPRINT_ERROR)
                              ? ENGINE_ERROR
                              : engine_record_encode(&encode_request, &record, &error);
    if (out_bits == ENGINE_ERROR)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line,
                          "  run fingerprint: the program did not encode; voxel_pm must name all three axes");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        track_error_report("fingerprint", &error);
        flatten_release(&flattened);
        return 1;
    }
    const unsigned int out_limbs = cycle_record_out_limbs(record);
    fields.limbs = out_limbs;
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  the print's record as a vector magnitude, field at offset:bits:");
        platform_line_out_ended();
    }
    for (unsigned int output = 0u; output < FINGERPRINT_OUTPUTS; output += 1u)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, " ");
        mmgr_line_decimal(output_line, fields.offset[output], 1u);
        mmgr_line_put(output_line, ":");
        mmgr_line_decimal(output_line, fields.bits[output], 1u);
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    unsigned int *const records = (unsigned int *)platform_cell_taken(
        ((embed_word)flattened.bodies * out_limbs + 1u) * EMBED_SIZEOF(unsigned int), platform_place_g_program_owner,
        PLATFORM_TIER_TEMPORARY);
    unsigned long long sweep = 0ULL;
    const unsigned long long started = engine_clock_microseconds();
    const EngineRecordSweep run = {
        record, {flattened.magnitudes}, {flattened.bodies}, EMBED_NULL, flattened.bodies, records, &sweep, &error};
    const int ok = (records != EMBED_NULL) && (engine_record_sweep(&run) == (long)flattened.bodies);
    const unsigned long long elapsed = engine_clock_microseconds() - started;
    unsigned long long crc = ~0ULL;
    for (embed_word limb = 0u; ok && (limb < (embed_word)flattened.bodies * out_limbs); limb += 1u)
    {
        for (unsigned int place = 0u; place < 4u; place += 1u)
        {
            crc = crc_step(CRC_TABLE, crc, (records[limb] >> (8u * place)) & 0xFFu);
        }
    }
    if (ok)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  fingerprint: ");
        mmgr_line_decimal(output_line, flattened.bodies, 1u);
        mmgr_line_put(output_line, " bodies, ");
        mmgr_line_decimal(output_line, FINGERPRINT_STEPS, 1u);
        mmgr_line_put(output_line, " steps, ");
        mmgr_line_decimal_signed(output_line, out_bits);
        mmgr_line_put(output_line, " bits a print in ");
        mmgr_line_decimal(output_line, out_limbs, 1u);
        mmgr_line_put(output_line, " limbs; the sweep ");
        mmgr_line_decimal(output_line, sweep, 1u);
        mmgr_line_put(output_line, " us, with the transfers ");
        mmgr_line_decimal(output_line, elapsed, 1u);
        mmgr_line_put(output_line, " us; CRC-64 of the prints ");
        mmgr_line_hex(output_line, ~crc, 16u);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    else
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  run fingerprint: the sweep errored");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        track_error_report("fingerprint sweep", &error);
    }
    const int indexed = ok && (flattened.bodies <= 0xFFFFFFFFULL);
    unsigned int *const reversed =
        indexed ? (unsigned int *)platform_cell_taken(((embed_word)flattened.bodies + 1u) * EMBED_SIZEOF(unsigned int),
                                                      platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
                : EMBED_NULL;
    unsigned int *const gathered =
        indexed ? (unsigned int *)platform_cell_taken(((embed_word)flattened.bodies * out_limbs + 1u) *
                                                          EMBED_SIZEOF(unsigned int),
                                                      platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
                : EMBED_NULL;
    for (unsigned long long lane_index = 0ULL; (reversed != EMBED_NULL) && (lane_index < flattened.bodies);
         lane_index += 1ULL)
    {
        reversed[lane_index] = (unsigned int)(flattened.bodies - 1ULL - lane_index);
    }
    unsigned long long gather_sweep = 0ULL;
    const EngineRecordSweep through = {
        record, {flattened.magnitudes}, {flattened.bodies}, reversed, flattened.bodies, gathered, &gather_sweep,
        &error};
    const int gather = (reversed != EMBED_NULL) && (gathered != EMBED_NULL) &&
                       (engine_record_sweep(&through) == (long)flattened.bodies);
    unsigned long long misplaced = 0ULL;
    for (unsigned long long lane_index = 0ULL; gather && (lane_index < flattened.bodies); lane_index += 1ULL)
    {
        misplaced += (EMBED_CALL(memor.cmp, MemoriaCfg, .src = &gathered[lane_index * out_limbs],
                                 .other = &records[(flattened.bodies - 1ULL - lane_index) * out_limbs],
                                 .bytes = out_limbs * EMBED_SIZEOF(unsigned int)) != 0)
                         ? 1ULL
                         : 0ULL;
    }
    if (gather)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line,
                      "  fingerprint through the index, every body read by the lane across from it: the sweep ");
        mmgr_line_decimal(output_line, gather_sweep, 1u);
        mmgr_line_put(output_line, " us; ");
        mmgr_line_decimal(output_line, misplaced, 1u);
        mmgr_line_put(output_line, " of ");
        mmgr_line_decimal(output_line, flattened.bodies, 1u);
        mmgr_line_put(output_line, " prints land away from their body");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    else if (ok)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  run fingerprint: the sweep through the index errored");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        track_error_report("fingerprint through the index", &error);
    }
    platform_cell_released(reversed, platform_place_g_program_owner);
    platform_cell_released(gathered, platform_place_g_program_owner);
    unsigned int *const host = ok ? (unsigned int *)platform_cell_taken(
                                        ((embed_word)flattened.bodies * out_limbs + 1u) * EMBED_SIZEOF(unsigned int),
                                        platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
                                  : EMBED_NULL;
    const unsigned long long host_started = engine_clock_microseconds();
    const EngineRecordSweep host_run = {
        EMBED_NULL, {flattened.magnitudes}, {flattened.bodies}, EMBED_NULL, flattened.bodies, host, EMBED_NULL, &error};
    const int ported =
        (host != EMBED_NULL) && (engine_record_host(&encode_request, &host_run) == (long)flattened.bodies);
    const unsigned long long host_elapsed = engine_clock_microseconds() - host_started;
    unsigned long long differ = 0ULL;
    for (unsigned long long body = 0ULL; ported && (body < flattened.bodies); body += 1ULL)
    {
        differ +=
            (EMBED_CALL(memor.cmp, MemoriaCfg, .src = &host[body * out_limbs], .other = &records[body * out_limbs],
                        .bytes = out_limbs * EMBED_SIZEOF(unsigned int)) != 0)
                ? 1ULL
                : 0ULL;
    }
    if (ported)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  fingerprint on the host, orior's exact integer: ");
        mmgr_line_decimal(output_line, host_elapsed, 1u);
        mmgr_line_put(output_line, " us; ");
        mmgr_line_decimal(output_line, differ, 1u);
        mmgr_line_put(output_line, " of ");
        mmgr_line_decimal(output_line, flattened.bodies, 1u);
        mmgr_line_put(output_line, " prints differ from the device");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    else if (ok)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  run fingerprint: the host port errored");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        track_error_report("fingerprint host port", &error);
    }
    const int vocabulary = ok ? run_vocabulary_proof(&flattened, records, &fields) : 1;
    const int paired = ok ? run_pair_proof(&flattened, records, &fields) : 1;
    const int steered = ok ? run_steer_proof(&flattened, records, &fields) : 1;
    platform_cell_released(host, platform_place_g_program_owner);
    platform_cell_released(records, platform_place_g_program_owner);
    cycle_record_release(record);
    flatten_release(&flattened);
    return (ok && gather && (misplaced == 0ULL) && ported && (differ == 0ULL) && (vocabulary == 0) && (paired == 0) &&
            (steered == 0))
               ? 0
               : 1;
}

static int run_flattened_prepare(const RunInputs *inputs, FlattenResident *flattened_set, unsigned long long **starts,
                                 TreeRules *rules)
{
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    if (flatten_read(inputs->set, flattened_set, &error) == 0)
    {
        track_error_report("flattened.iapx", &error);
        return 0;
    }
    const unsigned int sample_bits = flattened_set->layout.bits[MAX_TREE_FIELD_SAMPLE];
    const unsigned int sample_offset = flattened_set->layout.offset[MAX_TREE_FIELD_SAMPLE];
    // The starts last past this call until run_track gives them back. No call below the caller holds that life: the
    // persistent tier
    *starts = (unsigned long long *)platform_cell_cleared((embed_word)flattened_set->samples + 2u,
                                                          EMBED_SIZEOF(unsigned long long),
                                                          platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    int ok = (*starts != EMBED_NULL) && (sample_bits <= 32u);
    unsigned int previous = 0u;
    for (unsigned long long body = 0ULL; ok && (body < flattened_set->bodies); body += 1ULL)
    {
        const unsigned int sample = engine_packed_unsigned(
            &flattened_set->magnitudes[body * flattened_set->layout.limbs], sample_offset, sample_bits);
        ok = (sample < flattened_set->samples) && (sample >= previous);
        previous = sample;
        (*starts)[ok ? (sample + 1u) : 0u] += ok ? 1ULL : 0ULL;
    }
    for (unsigned int sample = 0u; ok && (sample < flattened_set->samples); sample += 1u)
    {
        (*starts)[sample + 1u] += (*starts)[sample];
    }
    if (ok == 0)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  flattened.iapx in ");
            mmgr_line_put(&engine_note.line, inputs->set);
            mmgr_line_put(&engine_note.line, " does not store its samples in order");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 0;
    }
    rules->flattened = flattened_set->magnitudes;
    rules->flattened_limbs = flattened_set->layout.limbs;
    rules->flattened_samples = flattened_set->samples;
    rules->flattened_names = flattened_set->names;
    rules->flattened_start = *starts;
    return 1;
}

typedef struct
{
    EngineRecordStep program[VELOCITY_STEPS];
    unsigned int outputs[VELOCITY_OUTPUTS];
    unsigned int bits[MAX_TREE_FIELDS + ENGINE_AXES];
    unsigned int offset[MAX_TREE_FIELDS + ENGINE_AXES];
    unsigned int output_offset[VELOCITY_OUTPUTS];
    unsigned int output_bits[VELOCITY_OUTPUTS];
    EngineRecordRequest encode_request;
} RunVelocity;

static int run_velocity_prepare(const FlattenResident *flattened, RunVelocity *velocity, CycleRecord **record,
                                TreeRules *rules)
{
    VelocityRequest request;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &request, .bytes = EMBED_SIZEOF(request), .val = 0);
    request.mass_field = MAX_TREE_FIELD_MASS;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = velocity->bits, .src = flattened->layout.bits,
               .bytes = MAX_TREE_FIELDS * EMBED_SIZEOF(unsigned int));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = velocity->offset, .src = flattened->layout.offset,
               .bytes = MAX_TREE_FIELDS * EMBED_SIZEOF(unsigned int));
    for (unsigned int axis = 0u; axis < ENGINE_AXES; axis += 1u)
    {
        request.sum_field[axis] = MAX_TREE_FIELD_SUM_Z + axis;
        request.lag_field[axis] = MAX_TREE_FIELDS + axis;
        velocity->bits[MAX_TREE_FIELDS + axis] = 32u;
        velocity->offset[MAX_TREE_FIELDS + axis] = 32u * axis;
    }
    EngineRecordRequest *const encode_request = &velocity->encode_request;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = encode_request, .bytes = EMBED_SIZEOF(*encode_request), .val = 0);
    encode_request->steps = velocity->program;
    encode_request->count = VELOCITY_STEPS;
    encode_request->field_bits = velocity->bits;
    encode_request->field_offset = velocity->offset;
    encode_request->fields = MAX_TREE_FIELDS + ENGINE_AXES;
    encode_request->in_limbs[VELOCITY_EARLIER] = flattened->layout.limbs;
    encode_request->in_limbs[VELOCITY_LATER] = flattened->layout.limbs;
    encode_request->in_limbs[VELOCITY_LAG] = ENGINE_AXES;
    encode_request->members = VELOCITY_MEMBERS;
    encode_request->outputs = velocity->outputs;
    encode_request->output_count = VELOCITY_OUTPUTS;
    encode_request->output_offset = velocity->output_offset;
    encode_request->output_bits = velocity->output_bits;
    *record = EMBED_NULL;
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    const long out_bits = (velocity_program(&request, velocity->program, velocity->outputs) == VELOCITY_ERROR)
                              ? ENGINE_ERROR
                              : engine_record_encode(encode_request, record, &error);
    if (out_bits == ENGINE_ERROR)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  velocity: the program did not encode");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        track_error_report("velocity", &error);
        return 0;
    }
    rules->velocity_record = *record;
    rules->velocity_encode_request = encode_request;
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  velocity: ");
        mmgr_line_decimal(output_line, VELOCITY_STEPS, 1u);
        mmgr_line_put(output_line, " steps, a record of ");
        mmgr_line_decimal_signed(output_line, out_bits);
        mmgr_line_put(output_line, " bits in ");
        mmgr_line_decimal(output_line, cycle_record_out_limbs(*record), 1u);
        mmgr_line_put(output_line, " limbs");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return 1;
}

typedef struct
{
    EngineRecordStep program[DIVISION_STEPS];
    unsigned int outputs[DIVISION_OUTPUTS];
    unsigned int output_offset[DIVISION_OUTPUTS];
    unsigned int output_bits[DIVISION_OUTPUTS];
    EngineRecordRequest encode_request;
} RunDivision;

static int run_division_prepare(const RunInputs *inputs, const FlattenResident *flattened, RunDivision *division,
                                CycleRecord **record, TreeRules *rules)
{
    DivisionRequest request;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &request, .bytes = EMBED_SIZEOF(request), .val = 0);
    request.mass_field = MAX_TREE_FIELD_MASS;
    for (unsigned int axis = 0u; axis < ENGINE_AXES; axis += 1u)
    {
        request.sum_field[axis] = MAX_TREE_FIELD_SUM_Z + axis;
        request.voxel_pm[axis] = inputs->voxel_pm[axis];
    }
    for (unsigned int moment = 0u; moment < DIVISION_MOMENTS; moment += 1u)
    {
        request.moment_field[moment] = MAX_TREE_FIELD_MOMENT_ZZ + moment;
    }
    EngineRecordRequest *const encode_request = &division->encode_request;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = encode_request, .bytes = EMBED_SIZEOF(*encode_request), .val = 0);
    encode_request->steps = division->program;
    encode_request->count = DIVISION_STEPS;
    encode_request->field_bits = flattened->layout.bits;
    encode_request->field_offset = flattened->layout.offset;
    encode_request->fields = MAX_TREE_FIELDS;
    for (unsigned int member = 0u; member < DIVISION_MEMBERS; member += 1u)
    {
        encode_request->in_limbs[member] = flattened->layout.limbs;
    }
    encode_request->members = DIVISION_MEMBERS;
    encode_request->outputs = division->outputs;
    encode_request->output_count = DIVISION_OUTPUTS;
    encode_request->output_offset = division->output_offset;
    encode_request->output_bits = division->output_bits;
    *record = EMBED_NULL;
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    const long out_bits = (division_program(&request, division->program, division->outputs) == DIVISION_ERROR)
                              ? ENGINE_ERROR
                              : engine_record_encode(encode_request, record, &error);
    if (out_bits == ENGINE_ERROR)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line,
                          "  division: the program did not encode; voxel_pm must name all three axes");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        track_error_report("division", &error);
        return 0;
    }
    rules->division_record = *record;
    rules->division_encode_request = encode_request;
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  division: ");
        mmgr_line_decimal(output_line, DIVISION_STEPS, 1u);
        mmgr_line_put(output_line, " steps, a record of ");
        mmgr_line_decimal_signed(output_line, out_bits);
        mmgr_line_put(output_line, " bits in ");
        mmgr_line_decimal(output_line, cycle_record_out_limbs(*record), 1u);
        mmgr_line_put(output_line, " limbs");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return 1;
}

typedef struct
{
    EngineRecordStep difference_program[CONTACT_SIDE_DIFFERENCE_STEPS];
    unsigned int difference_outputs[CONTACT_SIDE_DIFFERENCE_OUTPUTS];
    unsigned int difference_offset[CONTACT_SIDE_DIFFERENCE_OUTPUTS];
    unsigned int difference_bits[CONTACT_SIDE_DIFFERENCE_OUTPUTS];
    EngineRecordRequest difference_encode_request;
    EngineRecordStep retained_program[CONTACT_SIDE_SIGN_STEPS];
    unsigned int retained_outputs[CONTACT_SIDE_SIGN_OUTPUTS];
    unsigned int retained_offset[CONTACT_SIDE_SIGN_OUTPUTS];
    unsigned int retained_bits[CONTACT_SIDE_SIGN_OUTPUTS];
    EngineRecordRequest retained_encode_request;
} RunContactSide;

static int run_contact_side_prepare(const RunInputs *inputs, const FlattenResident *flattened, RunContactSide *side,
                                    CycleRecord **difference_record, CycleRecord **retained_record, TreeRules *rules)
{
    ContactSideDifferenceRequest difference;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &difference, .bytes = EMBED_SIZEOF(difference), .val = 0);
    difference.mass_field = MAX_TREE_FIELD_MASS;
    for (unsigned int axis = 0u; axis < ENGINE_AXES; axis += 1u)
    {
        difference.sum_field[axis] = MAX_TREE_FIELD_SUM_Z + axis;
        difference.voxel_pm[axis] = inputs->voxel_pm[axis];
    }
    EngineRecordRequest *const apart = &side->difference_encode_request;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = apart, .bytes = EMBED_SIZEOF(*apart), .val = 0);
    apart->steps = side->difference_program;
    apart->count = CONTACT_SIDE_DIFFERENCE_STEPS;
    apart->field_bits = flattened->layout.bits;
    apart->field_offset = flattened->layout.offset;
    apart->fields = MAX_TREE_FIELDS;
    apart->in_limbs[CONTACT_SIDE_ONE] = flattened->layout.limbs;
    apart->in_limbs[CONTACT_SIDE_OTHER] = flattened->layout.limbs;
    apart->members = CONTACT_SIDE_MEMBERS;
    apart->outputs = side->difference_outputs;
    apart->output_count = CONTACT_SIDE_DIFFERENCE_OUTPUTS;
    apart->output_offset = side->difference_offset;
    apart->output_bits = side->difference_bits;
    *difference_record = EMBED_NULL;
    *retained_record = EMBED_NULL;
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    const long apart_bits = (contact_side_difference_program(&difference, side->difference_program,
                                                             side->difference_outputs) == CONTACT_SIDE_ERROR)
                                ? ENGINE_ERROR
                                : engine_record_encode(apart, difference_record, &error);
    if (apart_bits == ENGINE_ERROR)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line,
                          "  contact side: the difference program did not encode; voxel_pm must name all three axes");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        track_error_report("contact side difference", &error);
        return 0;
    }
    ContactSideSignRequest retained;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &retained, .bytes = EMBED_SIZEOF(retained), .val = 0);
    for (unsigned int axis = 0u; axis < ENGINE_AXES; axis += 1u)
    {
        retained.difference_field[axis] = axis;
    }
    const unsigned int apart_limbs = cycle_record_out_limbs(*difference_record);
    EngineRecordRequest *const verdict = &side->retained_encode_request;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = verdict, .bytes = EMBED_SIZEOF(*verdict), .val = 0);
    verdict->steps = side->retained_program;
    verdict->count = CONTACT_SIDE_SIGN_STEPS;
    verdict->field_bits = side->difference_bits;
    verdict->field_offset = side->difference_offset;
    verdict->fields = CONTACT_SIDE_DIFFERENCE_OUTPUTS;
    verdict->in_limbs[CONTACT_SIDE_BEFORE] = apart_limbs;
    verdict->in_limbs[CONTACT_SIDE_AFTER] = apart_limbs;
    verdict->members = CONTACT_SIDE_MEMBERS;
    verdict->outputs = side->retained_outputs;
    verdict->output_count = CONTACT_SIDE_SIGN_OUTPUTS;
    verdict->output_offset = side->retained_offset;
    verdict->output_bits = side->retained_bits;
    const long retained_bit_count =
        (contact_side_sign_program(&retained, side->retained_program, side->retained_outputs) == CONTACT_SIDE_ERROR)
            ? ENGINE_ERROR
            : engine_record_encode(verdict, retained_record, &error);
    if (retained_bit_count == ENGINE_ERROR)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  contact side: the verdict program did not encode");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        track_error_report("contact side verdict", &error);
        return 0;
    }
    rules->contact_difference_record = *difference_record;
    rules->contact_difference_encode_request = apart;
    rules->contact_retained_record = *retained_record;
    rules->contact_retained_encode_request = verdict;
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  contact side: the difference, ");
        mmgr_line_decimal(output_line, CONTACT_SIDE_DIFFERENCE_STEPS, 1u);
        mmgr_line_put(output_line, " steps, a record of ");
        mmgr_line_decimal_signed(output_line, apart_bits);
        mmgr_line_put(output_line, " bits in ");
        mmgr_line_decimal(output_line, apart_limbs, 1u);
        mmgr_line_put(output_line, " limbs; the verdict, ");
        mmgr_line_decimal(output_line, CONTACT_SIDE_SIGN_STEPS, 1u);
        mmgr_line_put(output_line, " steps, ");
        mmgr_line_decimal_signed(output_line, retained_bit_count);
        mmgr_line_put(output_line, " bits in ");
        mmgr_line_decimal(output_line, cycle_record_out_limbs(*retained_record), 1u);
        mmgr_line_put(output_line, " limbs");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return 1;
}

static int run_print_match_prepare(const RunInputs *inputs, const FlattenResident *flattened, unsigned int **prints,
                                   CycleRecord **pair, TreeRules *rules)
{
    FingerprintRequest print;
    run_print_request(inputs, &print);
    EngineRecordStep program[FINGERPRINT_STEPS];
    unsigned int outputs[FINGERPRINT_OUTPUTS];
    CycleRecord *record = EMBED_NULL;
    RunPrintFields fields;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &fields, .bytes = EMBED_SIZEOF(fields), .val = 0);
    const EngineRecordRequest encode_request = {program,
                                                FINGERPRINT_STEPS,
                                                flattened->layout.bits,
                                                flattened->layout.offset,
                                                MAX_TREE_FIELDS,
                                                {flattened->layout.limbs},
                                                1u,
                                                outputs,
                                                FINGERPRINT_OUTPUTS,
                                                fields.offset,
                                                fields.bits};
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    int ok = (fingerprint_program(&print, program, outputs) != FINGERPRINT_ERROR) &&
             (engine_record_encode(&encode_request, &record, &error) != ENGINE_ERROR);
    const unsigned int limbs = ok ? cycle_record_out_limbs(record) : 0u;
    fields.limbs = limbs;
    // The prints last past this call until run_track gives them back. No call below the caller holds that life: the
    // persistent tier
    *prints = ok ? (unsigned int *)platform_cell_taken(((embed_word)flattened->bodies * limbs + 1u) *
                                                           EMBED_SIZEOF(unsigned int),
                                                       platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT)
                 : EMBED_NULL;
    unsigned long long sweep = 0ULL;
    const EngineRecordSweep run = {
        record, {flattened->magnitudes}, {flattened->bodies}, EMBED_NULL, flattened->bodies, *prints, &sweep, &error};
    ok = ok && (*prints != EMBED_NULL) && (engine_record_sweep(&run) == (long)flattened->bodies);
    cycle_record_release(record);
    ok = ok && (run_pair_encode(&fields, pair, &error) != ENGINE_ERROR);
    if (ok == 0)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  print match: the prints or the pair program errored");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        track_error_report("print match", &error);
        return 0;
    }
    rules->print_pair = *pair;
    rules->prints = *prints;
    rules->print_limbs = limbs;
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  print match: ");
        mmgr_line_decimal(output_line, flattened->bodies, 1u);
        mmgr_line_put(output_line, " bodies of ");
        mmgr_line_decimal(output_line, flattened->samples, 1u);
        mmgr_line_put(output_line, " samples printed in one sweep of ");
        mmgr_line_decimal(output_line, sweep, 1u);
        mmgr_line_put(output_line, " us");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return 1;
}

static int run_track(const TreeRules *rules, const RunInputs *inputs)
{
    TreeRules matched = *rules;
    FlattenResident flattened;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &flattened, .bytes = EMBED_SIZEOF(flattened), .val = 0);
    unsigned int *prints = EMBED_NULL;
    unsigned long long *starts = EMBED_NULL;
    CycleRecord *pair = EMBED_NULL;
    CycleRecord *velocity_record = EMBED_NULL;
    CycleRecord *division_record = EMBED_NULL;
    RunVelocity *const velocity = (RunVelocity *)platform_cell_cleared(
        1u, EMBED_SIZEOF(RunVelocity), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    RunDivision *const division = (RunDivision *)platform_cell_cleared(
        1u, EMBED_SIZEOF(RunDivision), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    CycleRecord *difference_record = EMBED_NULL;
    CycleRecord *retained_record = EMBED_NULL;
    RunContactSide *const side = (RunContactSide *)platform_cell_cleared(
        1u, EMBED_SIZEOF(RunContactSide), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    int ready = (velocity != EMBED_NULL) && (division != EMBED_NULL) && (side != EMBED_NULL) &&
                (((rules->print_match == 0) && (rules->velocity == 0) && (rules->division == 0) &&
                  (rules->contact_side == 0)) ||
                 (run_flattened_prepare(inputs, &flattened, &starts, &matched) != 0));
    ready = ready &&
            ((rules->print_match == 0) || (run_print_match_prepare(inputs, &flattened, &prints, &pair, &matched) != 0));
    ready = ready &&
            ((rules->velocity == 0) || (run_velocity_prepare(&flattened, velocity, &velocity_record, &matched) != 0));
    ready = ready && ((rules->division == 0) ||
                      (run_division_prepare(inputs, &flattened, division, &division_record, &matched) != 0));
    ready = ready &&
            ((rules->contact_side == 0) ||
             (run_contact_side_prepare(inputs, &flattened, side, &difference_record, &retained_record, &matched) != 0));
    if (ready == 0)
    {
        platform_cell_released(prints, platform_place_g_program_owner);
        platform_cell_released(starts, platform_place_g_program_owner);
        cycle_record_release(pair);
        cycle_record_release(velocity_record);
        cycle_record_release(division_record);
        cycle_record_release(difference_record);
        cycle_record_release(retained_record);
        platform_cell_released(velocity, platform_place_g_program_owner);
        platform_cell_released(division, platform_place_g_program_owner);
        platform_cell_released(side, platform_place_g_program_owner);
        flatten_release(&flattened);
        return 1;
    }
    const char *const line_of_rules = log_rules_set(rules);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  rules:");
        mmgr_line_put(output_line, line_of_rules);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put_columns(output_line, "sample", 24u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_columns(output_line, "edges", 6u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put(output_line, "correct/branched/wrong/no link/missed");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    EdgeResults pooled;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &pooled, .bytes = EMBED_SIZEOF(pooled), .val = 0);
    const unsigned long long started = engine_clock_microseconds() / 1000ULL;
    int failures = 0;
    for (unsigned int sample = 0u; sample < inputs->count; sample += 1u)
    {
        EdgeResults results;
        if (score_sample(inputs->set, inputs->source, inputs->samples[sample], &matched, &results) == 0)
        {
            {
                EngineNote engine_note;
                engine_note_begun(&engine_note);
                mmgr_line_put(&engine_note.line, "  ");
                mmgr_line_put(&engine_note.line, inputs->samples[sample]);
                mmgr_line_put(&engine_note.line, " failed");
                mmgr_line_ch(&engine_note.line, '\n');
                engine_note_written(&engine_note);
            }
            failures += 1;
            continue;
        }
        pooled.correct += results.correct;
        pooled.branched += results.branched;
        pooled.wrong += results.wrong;
        pooled.unlinked += results.unlinked;
        pooled.missed += results.missed;
    }
    const unsigned long long total = pooled.correct + pooled.branched + pooled.wrong + pooled.unlinked + pooled.missed;
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "\n  POOLED over ");
        mmgr_line_decimal(output_line, total, 1u);
        mmgr_line_put(output_line, " ground truth edges:");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    if (total > 0ULL)
    {
        const char *const names[5] = {"correct link", "target among branches", "wrong link", "no link made",
                                      "endpoint undetected"};
        const unsigned long long values[5] = {pooled.correct, pooled.branched, pooled.wrong, pooled.unlinked,
                                              pooled.missed};
        for (unsigned int row = 0u; row < 5u; row += 1u)
        {
            unsigned long long percent = 0ULL;
            unsigned long long tenth = 0ULL;
            engine_percent_of(values[row], total, &percent, &tenth);
            {
                VerbaLinea *const output_line = platform_line_out();
                mmgr_line_put(output_line, "    ");
                mmgr_line_put_columns(output_line, names[row], 22u);
                mmgr_line_put(output_line, " ");
                mmgr_line_decimal_columns(output_line, values[row], 5u);
                mmgr_line_put(output_line, "   ");
                mmgr_line_decimal(output_line, percent, 1u);
                mmgr_line_put(output_line, ".");
                mmgr_line_decimal(output_line, tenth, 1u);
                mmgr_line_ch(output_line, '%');
                mmgr_line_ch(output_line, '\n');
                platform_line_out_ended();
            }
        }
    }
    if ((link_counts()->web_queried + link_counts()->web_capped) > 0ULL)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "    web: queried ");
        mmgr_line_decimal(output_line, link_counts()->web_queried, 1u);
        mmgr_line_put(output_line, " objects, moved ");
        mmgr_line_decimal(output_line, link_counts()->web_moved, 1u);
        mmgr_line_put(output_line, ", capped ");
        mmgr_line_decimal(output_line, link_counts()->web_capped, 1u);
        mmgr_line_put(output_line, " over ");
        mmgr_line_decimal(output_line, WEB_MEMBERS, 1u);
        mmgr_line_put(output_line, " bodies");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    if ((link_counts()->mutual_alone + link_counts()->mutual_split + link_counts()->mutual_empty) > 0ULL)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "    mutual: ");
        mmgr_line_decimal(output_line,
                          link_counts()->mutual_alone + link_counts()->mutual_split + link_counts()->mutual_empty, 1u);
        mmgr_line_put(output_line, " cells, one survivor ");
        mmgr_line_decimal(output_line, link_counts()->mutual_alone, 1u);
        mmgr_line_put(output_line, ", several ");
        mmgr_line_decimal(output_line, link_counts()->mutual_split, 1u);
        mmgr_line_put(output_line, ", none ");
        mmgr_line_decimal(output_line, link_counts()->mutual_empty, 1u);
        mmgr_line_put(output_line, ", moved ");
        mmgr_line_decimal(output_line, link_counts()->mutual_moved, 1u);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    survey_report();
    EngineBodiesResults results;
    engine_bodies_results(&results);
    if (results.frames != 0ULL)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "    bodies: proved on ");
        mmgr_line_decimal(output_line, results.proven, 1u);
        mmgr_line_put(output_line, " of ");
        mmgr_line_decimal(output_line, results.frames, 1u);
        mmgr_line_put(output_line, " frames, ");
        mmgr_line_decimal(output_line, results.bodies, 1u);
        mmgr_line_put(output_line, " bodies, ");
        mmgr_line_decimal(output_line, results.bodies / results.frames, 1u);
        mmgr_line_put(output_line, " per frame, mean level index ");
        mmgr_line_decimal(output_line, results.levels / results.frames, 1u);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    EngineResidualResults residual;
    engine_residual_results(&residual);
    if (residual.frames != 0ULL)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "    residual: ");
        mmgr_line_decimal(output_line, residual.frames, 1u);
        mmgr_line_put(output_line, " frames, the key ");
        mmgr_line_decimal(output_line, residual.key_microseconds, 1u);
        mmgr_line_put(output_line, " us, the unit sweeps ");
        mmgr_line_decimal(output_line, residual.sweep_microseconds, 1u);
        mmgr_line_put(output_line, " us; proved on ");
        mmgr_line_decimal(output_line, residual.proved_frames, 1u);
        mmgr_line_put(output_line, " frames, ");
        mmgr_line_decimal(output_line, residual.differing_frames, 1u);
        mmgr_line_put(output_line, " differ (");
        mmgr_line_decimal(output_line, residual.differing_lanes, 1u);
        mmgr_line_put(output_line, " lanes)");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    const unsigned long long wall = (engine_clock_microseconds() / 1000ULL) - started;
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "\n  ");
        mmgr_line_decimal(output_line, wall, 1u);
        mmgr_line_put(output_line, " ms");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    PlatformFile *const log = log_open();
    if (log != EMBED_NULL)
    {
        char when[32];
        log_when(when, EMBED_SIZEOF(when));
        {
            mmgr_line_put(platform_file_line(log), when);
            mmgr_line_put(platform_file_line(log), "\trun\t");
            mmgr_line_put(platform_file_line(log), log_rules());
            mmgr_line_put(platform_file_line(log), "\t");
            mmgr_line_decimal(platform_file_line(log), inputs->count, 1u);
            mmgr_line_put(platform_file_line(log), " samples, ");
            mmgr_line_decimal_signed(platform_file_line(log), failures);
            mmgr_line_put(platform_file_line(log), " failed\t0\t0\t0\t0\t0\t");
            mmgr_line_decimal(platform_file_line(log), total, 1u);
            mmgr_line_put(platform_file_line(log), "\t");
            mmgr_line_decimal(platform_file_line(log), pooled.correct, 1u);
            mmgr_line_put(platform_file_line(log), "\t");
            mmgr_line_decimal(platform_file_line(log), pooled.branched, 1u);
            mmgr_line_put(platform_file_line(log), "\t");
            mmgr_line_decimal(platform_file_line(log), pooled.wrong, 1u);
            mmgr_line_put(platform_file_line(log), "\t");
            mmgr_line_decimal(platform_file_line(log), pooled.unlinked, 1u);
            mmgr_line_put(platform_file_line(log), "\t");
            mmgr_line_decimal(platform_file_line(log), pooled.missed, 1u);
            mmgr_line_put(platform_file_line(log), "\t0\t0\t0\t0\t0\t0\t0\t0\t");
            mmgr_line_decimal(platform_file_line(log), wall, 1u);
            mmgr_line_put(platform_file_line(log), "\t0\t");
            mmgr_line_decimal(platform_file_line(log), link_counts()->web_queried, 1u);
            mmgr_line_put(platform_file_line(log), "\t");
            mmgr_line_decimal(platform_file_line(log), link_counts()->web_moved, 1u);
            mmgr_line_put(platform_file_line(log), "\t");
            mmgr_line_decimal(platform_file_line(log), link_counts()->web_capped, 1u);
            mmgr_line_put(platform_file_line(log), "\t");
            mmgr_line_decimal(platform_file_line(log), WEB_MEMBERS, 1u);
            mmgr_line_put(platform_file_line(log), "\t");
            mmgr_line_decimal(platform_file_line(log), link_counts()->damp_leaves, 1u);
            mmgr_line_put(platform_file_line(log), "\t");
            mmgr_line_decimal(platform_file_line(log), link_counts()->damp_landings, 1u);
            mmgr_line_put(platform_file_line(log), "\t");
            mmgr_line_decimal(platform_file_line(log), (unsigned long long)DAMP_DEVIATIONS, 1u);
            mmgr_line_put(platform_file_line(log), "\n");
        }
        platform_file_close(log);
    }
    platform_cell_released(prints, platform_place_g_program_owner);
    platform_cell_released(starts, platform_place_g_program_owner);
    cycle_record_release(pair);
    cycle_record_release(velocity_record);
    cycle_record_release(division_record);
    cycle_record_release(difference_record);
    cycle_record_release(retained_record);
    platform_cell_released(velocity, platform_place_g_program_owner);
    platform_cell_released(division, platform_place_g_program_owner);
    platform_cell_released(side, platform_place_g_program_owner);
    flatten_release(&flattened);
    return failures;
}

int program_main(int argc, char **argv)
{
    TreeRules rules;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &rules, .bytes = EMBED_SIZEOF(rules), .val = 0);
    rules.resolve = 1;
    RunInputs inputs;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &inputs, .bytes = EMBED_SIZEOF(inputs), .val = 0);
    const char *cfg_out = EMBED_NULL;
    // --gate-still: the sort's gate also takes each source's still place; the sort alone reads it
    unsigned int gate_still = 0u;
    // The costs of the sort are those of O7: the level of each distance in the pooled count of first-rank links of the
    // sample. With --cost-distance, the weighted squared distances of the first pass stay. The sort alone reads it
    unsigned int cost_first = 1u;
    // the file that --plan names for the stages of the schedule, or EMBED_NULL
    const char *schedule_path = EMBED_NULL;
    // the bytes of the device that one stage of the schedule can take, which --budget gives, or 0
    unsigned long long schedule_budget = 0ULL;
    int argument = 1;
    while ((argument < argc) && (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = argv[argument],
                                            .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "--", .ci = EMBED_FALSE)))
    {
        const char *const flag = argv[argument];
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = flag, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "--pick",
                       .ci = EMBED_FALSE))
        {
            rules.pick = 1;
        }
        else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = flag, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "--share", .ci = EMBED_FALSE))
        {
            rules.share = 1;
        }
        else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = flag, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "--agree", .ci = EMBED_FALSE))
        {
            rules.agree = 1;
        }
        else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = flag, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "--unbound", .ci = EMBED_FALSE))
        {
            rules.unbound = 1;
        }
        else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = flag, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "--cast", .ci = EMBED_FALSE))
        {
            rules.cast = 1;
        }
        else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = flag, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "--parallax", .ci = EMBED_FALSE))
        {
            rules.parallax = 1;
        }
        else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = flag, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "--arc", .ci = EMBED_FALSE))
        {
            rules.arc = 1;
        }
        else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = flag, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "--settle", .ci = EMBED_FALSE))
        {
            rules.settle = 1;
        }
        else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = flag, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "--web", .ci = EMBED_FALSE))
        {
            rules.web = 1;
        }
        else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = flag, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "--damp", .ci = EMBED_FALSE))
        {
            rules.damp = 1;
        }
        else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = flag, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "--dish", .ci = EMBED_FALSE))
        {
            rules.dish = 1;
        }
        else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = flag, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "--vote", .ci = EMBED_FALSE))
        {
            rules.vote = 1;
        }
        else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = flag, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "--mutual", .ci = EMBED_FALSE))
        {
            rules.mutual = 1;
        }
        else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = flag, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "--tower", .ci = EMBED_FALSE))
        {
            rules.tower = 1;
        }
        else if ((EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = flag, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                             .other = "--plan", .ci = EMBED_FALSE)) &&
                 (argument + 1 < argc))
        {
            argument += 1;
            schedule_path = argv[argument];
        }
        else if ((EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = flag, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                             .other = "--budget", .ci = EMBED_FALSE)) &&
                 (argument + 1 < argc))
        {
            argument += 1;
            schedule_budget =
                EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = argv[argument], .end = EMBED_NULL, .base = 10);
        }
        else if ((EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = flag, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                             .other = "--run", .ci = EMBED_FALSE)) &&
                 (argument + 1 < argc))
        {
            argument += 1;
            RunPart part = RUN_TRACK;
            if (run_part_named(argv[argument], &part) == 0)
            {
                {
                    EngineNote engine_note;
                    engine_note_begun(&engine_note);
                    mmgr_line_put(&engine_note.line, "  --run ");
                    mmgr_line_put(&engine_note.line, argv[argument]);
                    mmgr_line_put(
                        &engine_note.line,
                        ": the parts are schedule, iapx-prove, entropy, floor, flatten, track, fingerprint, scan, "
                        "flicker, lines, neighbors, clips, pixels, moments, sort, output and faces, each named once");
                    mmgr_line_ch(&engine_note.line, '\n');
                    engine_note_written(&engine_note);
                }
                return 2;
            }
            if (run_part_named_already(part) != 0)
            {
                {
                    EngineNote engine_note;
                    engine_note_begun(&engine_note);
                    mmgr_line_put(&engine_note.line, "  --run ");
                    mmgr_line_put(&engine_note.line, argv[argument]);
                    mmgr_line_put(&engine_note.line, ": the part is named twice; each part runs once");
                    mmgr_line_ch(&engine_note.line, '\n');
                    engine_note_written(&engine_note);
                }
                return 2;
            }
            s_parts[s_part_count] = part;
            s_part_count += 1u;
        }
        else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = flag, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "--survey", .ci = EMBED_FALSE))
        {
            survey_on();
        }
        else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = flag, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "--ingest", .ci = EMBED_FALSE))
        {
            s_ingest = 1u;
        }
        else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = flag, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "--override", .ci = EMBED_FALSE))
        {
            s_override = 1u;
        }
        else if (((EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = flag, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                              .other = "--source", .ci = EMBED_FALSE)) ||
                  (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = flag, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                              .other = "--set", .ci = EMBED_FALSE)) ||
                  (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = flag, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                              .other = "--axes", .ci = EMBED_FALSE))) &&
                 (argument + 1 < argc))
        {
            char **const path_field =
                (flag[2] == 's') ? ((flag[3] == 'o') ? &inputs.source : &inputs.set) : &inputs.axes;
            argument += 1;
            platform_cell_released(*path_field, platform_place_g_program_owner);
            *path_field = cfg_copy(argv[argument]);
        }
        else if ((EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = flag, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                             .other = "--channel", .ci = EMBED_FALSE)) &&
                 (argument + 1 < argc))
        {
            argument += 1;
            unsigned int channel = 0u;
            // Explicit cast reads the byte of the argument as its code point
            for (const char *digit = argv[argument];
                 EMBED_CALL(ascii.in, AsciiCfg, .type = MMGR_ASCII_NUM, .byte = (embed_u8)*digit) && (channel < 65536u);
                 digit += 1u)
            {
                channel = (channel * 10u) + (unsigned int)(*digit - '0');
            }
            inputs.channel = channel;
        }
        else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = flag, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "--mass", .ci = EMBED_FALSE))
        {
            rules.mass = 1;
        }
        else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = flag, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "--forest", .ci = EMBED_FALSE))
        {
            rules.forest = 1;
        }
        else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = flag, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "--cohere", .ci = EMBED_FALSE))
        {
            rules.cohere = 1;
        }
        else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = flag, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "--accrue", .ci = EMBED_FALSE))
        {
            rules.accrue = 1;
        }
        else if ((EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = flag, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                             .other = "--spiral", .ci = EMBED_FALSE)) &&
                 (argument + 1 < argc))
        {
            argument += 1;
            rules.spiral = (unsigned int)(unsigned long)EMBED_CALL(
                cellul.to_ulong_in, TransfiguroCfg, .src = argv[argument], .end = EMBED_NULL, .base = 10);
        }
        else if ((EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = flag, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                             .other = "--nodes", .ci = EMBED_FALSE)) &&
                 (argument + 1 < argc))
        {
            argument += 1;
            if (!name_output(&rules, &inputs, 6u, argv[argument]))
            {
                return 2;
            }
        }
        else if ((EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = flag, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                             .other = "--log", .ci = EMBED_FALSE)) &&
                 (argument + 1 < argc))
        {
            argument += 1;
            log_path_set(argv[argument]);
        }
        else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = flag, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "--focus", .ci = EMBED_FALSE))
        {
            rules.focus = 1;
            rules.arms = (rules.arms == 0u) ? 1u : rules.arms;
            rules.climb = (rules.climb == 0) ? 1 : rules.climb;
        }
        else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = flag, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "--merge-split", .ci = EMBED_FALSE))
        {
            rules.merge_split = 1;
        }
        else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = flag, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "--merge-target", .ci = EMBED_FALSE))
        {
            rules.merge_target = 1;
        }
        else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = flag, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "--forward-only", .ci = EMBED_FALSE))
        {
            rules.forward_only = 1;
        }
        else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = flag, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "--retain-view", .ci = EMBED_FALSE))
        {
            rules.retain_view = 1;
        }
        else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = flag, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "--no-resolve", .ci = EMBED_FALSE))
        {
            rules.resolve = 0;
        }
        else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = flag, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "--climb", .ci = EMBED_FALSE))
        {
            rules.climb = 1;
        }
        else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = flag, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "--print-match", .ci = EMBED_FALSE))
        {
            rules.print_match = 1;
        }
        else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = flag, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "--velocity", .ci = EMBED_FALSE))
        {
            rules.velocity = 1;
            rules.climb = (rules.climb == 0) ? 1 : rules.climb;
        }
        else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = flag, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "--mass-band", .ci = EMBED_FALSE))
        {
            rules.mass_band = 1;
        }
        else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = flag, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "--division", .ci = EMBED_FALSE))
        {
            rules.division = 1;
            rules.climb = (rules.climb == 0) ? 1 : rules.climb;
        }
        else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = flag, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "--contact-side", .ci = EMBED_FALSE))
        {
            rules.contact_side = 1;
            rules.climb = (rules.climb == 0) ? 1 : rules.climb;
        }
        else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = flag, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "--box", .ci = EMBED_FALSE))
        {
            rules.box = 1;
            rules.climb = (rules.climb == 0) ? 1 : rules.climb;
        }
        else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = flag, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "--core", .ci = EMBED_FALSE))
        {
            rules.core = 1;
            rules.climb = (rules.climb == 0) ? 1 : rules.climb;
        }
        else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = flag, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "--residual-key", .ci = EMBED_FALSE))
        {
            rules.unit_sweep = ENGINE_RESIDUAL_BY_KEY;
        }
        else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = flag, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "--unit-sweep-prove", .ci = EMBED_FALSE))
        {
            rules.unit_sweep = ENGINE_RESIDUAL_BOTH_PROVED;
        }
        else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = flag, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "--box-history", .ci = EMBED_FALSE))
        {
            rules.box_history = 1;
            rules.climb = (rules.climb == 0) ? 1 : rules.climb;
        }
        else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = flag, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "--marginal", .ci = EMBED_FALSE))
        {
            rules.marginal = 1;
            rules.climb = (rules.climb == 0) ? 1 : rules.climb;
        }
        else if ((EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = flag, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                             .other = "--cfg", .ci = EMBED_FALSE)) &&
                 (argument + 1 < argc))
        {
            argument += 1;
            if (!apply_cfg(argv[argument], &rules, &inputs))
            {
                return 2;
            }
        }
        else if ((EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = flag, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                             .other = "--cfg-out", .ci = EMBED_FALSE)) &&
                 (argument + 1 < argc))
        {
            argument += 1;
            cfg_out = argv[argument];
        }
        else if ((EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = flag, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                             .other = "--edges", .ci = EMBED_FALSE)) &&
                 (argument + 1 < argc))
        {
            argument += 1;
            if (!name_output(&rules, &inputs, 0u, argv[argument]))
            {
                return 2;
            }
        }
        else if ((EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = flag, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                             .other = "--pool", .ci = EMBED_FALSE)) &&
                 (argument + 1 < argc))
        {
            argument += 1;
            if (!name_output(&rules, &inputs, 5u, argv[argument]))
            {
                return 2;
            }
        }
        else if ((EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = flag, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                             .other = "--export", .ci = EMBED_FALSE)) &&
                 (argument + 1 < argc))
        {
            argument += 1;
            if (!name_output(&rules, &inputs, 2u, argv[argument]))
            {
                return 2;
            }
        }
        else if ((EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = flag, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                             .other = "--object", .ci = EMBED_FALSE)) &&
                 (argument + 1 < argc))
        {
            argument += 1;
            if (!name_output(&rules, &inputs, 3u, argv[argument]))
            {
                return 2;
            }
        }
        else if ((EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = flag, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                             .other = "--vis", .ci = EMBED_FALSE)) &&
                 (argument + 1 < argc))
        {
            argument += 1;
            if (!name_output(&rules, &inputs, 4u, argv[argument]))
            {
                return 2;
            }
        }
        else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = flag, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "--sticky", .ci = EMBED_FALSE))
        {
            rules.sticky = 1;
            rules.climb = (rules.climb == 0) ? 1 : rules.climb;
        }
        else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = flag, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "--motion-check", .ci = EMBED_FALSE))
        {
            rules.motion_check = 1;
        }
        else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = flag, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "--gate-still", .ci = EMBED_FALSE))
        {
            gate_still = 1u;
        }
        else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = flag, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "--cost-distance", .ci = EMBED_FALSE))
        {
            cost_first = 0u;
        }
        else if ((EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = flag, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                             .other = "--null", .ci = EMBED_FALSE)) &&
                 ((argument + 1) < argc))
        {
            argument += 1;
            unsigned int draws = 0u;
            // Explicit cast reads the byte of the argument as its code point
            for (const char *digit = argv[argument];
                 EMBED_CALL(ascii.in, AsciiCfg, .type = MMGR_ASCII_NUM, .byte = (embed_u8)*digit) && (draws < 4096u);
                 digit += 1u)
            {
                draws = (draws * 10u) + (unsigned int)(*digit - '0');
            }
            rules.null_draws = draws;
            rules.climb = (rules.climb == 0) ? 1 : rules.climb;
        }
        else if ((EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = flag, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                             .other = "--arms", .ci = EMBED_FALSE)) &&
                 ((argument + 1) < argc))
        {
            argument += 1;
            unsigned int arms = 0u;
            // Explicit cast reads the byte of the argument as its code point
            for (const char *digit = argv[argument];
                 EMBED_CALL(ascii.in, AsciiCfg, .type = MMGR_ASCII_NUM, .byte = (embed_u8)*digit) && (arms < 64u);
                 digit += 1u)
            {
                arms = (arms * 10u) + (unsigned int)(*digit - '0');
            }
            rules.arms = arms;
            rules.climb = (rules.climb == 0) ? 1 : rules.climb;
        }
        else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = flag, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "--climb-host", .ci = EMBED_FALSE))
        {
            rules.climb = 2;
        }
        else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = flag, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "--climb-check", .ci = EMBED_FALSE))
        {
            rules.climb = 3;
        }
        else if ((EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = flag, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                             .other = "--coherence", .ci = EMBED_FALSE)) &&
                 (argument + 1 < argc))
        {
            argument += 1;
            if (!name_output(&rules, &inputs, 1u, argv[argument]))
            {
                return 2;
            }
        }
        else
        {
            {
                EngineNote engine_note;
                engine_note_begun(&engine_note);
                mmgr_line_put(&engine_note.line, "  unknown flag ");
                mmgr_line_put(&engine_note.line, flag);
                mmgr_line_ch(&engine_note.line, '\n');
                engine_note_written(&engine_note);
            }
            return 2;
        }
        argument += 1;
    }
    if (argument < argc)
    {
        platform_cell_released(inputs.set, platform_place_g_program_owner);
        inputs.set = cfg_copy(argv[argument]);
        argument += 1;
    }
    if (argument < argc)
    {
        for (unsigned int index = 0u; index < inputs.count; index += 1u)
        {
            platform_cell_released(inputs.samples[index], platform_place_g_program_owner);
        }
        platform_cell_released(inputs.samples, platform_place_g_program_owner);
        inputs.count = (unsigned int)(argc - argument);
        // The program reads its sample names once and keeps them to its end: the persistent tier
        inputs.samples = (char **)platform_cell_cleared((embed_word)inputs.count + 1u, EMBED_SIZEOF(char *),
                                                        platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
        for (unsigned int index = 0u; inputs.samples && (index < inputs.count); index += 1u)
        {
            inputs.samples[index] = cfg_copy(argv[argument + (int)index]);
        }
    }
    if (!inputs.count && inputs.first)
    {
        first_samples(&inputs, s_ingest != 0u);
    }
    if ((s_ingest != 0u) && (s_part_count != 0u))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(
                &engine_note.line,
                "  --ingest is its own step: it prepares the set and runs nothing, so no --run part goes with it");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 2;
    }
    if (!inputs.set || !inputs.count || ((s_ingest != 0u) && !inputs.source))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(
                &engine_note.line,
                "usage: track_driver --ingest --source directory [--axes tzyx] [--channel c] <set> [<sample> ...]\n    "
                "   track_driver [--cfg run.cfg] [--cfg-out effective.cfg] [--run part ...] [--plan path] [--budget "
                "bytes] [--pick] "
                "[--merge-split] [--merge-target] [--forward-only] [--retain-view] [--no-resolve] [--climb] [--edges "
                "path] [--object directory] [<set> [<sample> ...]]\n  the source is the dataset as it came; the set "
                "contains one <sample>/<sample>.iapx per sample, made from the source by --ingest and by nothing "
                "else\n  --run names one part; each part once, the parts running in the order given: schedule, "
                "iapx-prove, entropy, floor, flatten, track, fingerprint, scan, flicker, lines, neighbors, clips, "
                "pixels, moments, sort, output, faces\n  a .cfg names the source, the set and the samples in its input "
                "section; positional words override it\n  every part but output and faces, and --ingest, is one job on "
                "the system's tessera daemon; --override admits a job that "
                "declares more than its request's tracked peak. output and faces are host parts and request no job");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 2;
    }
    if ((s_ingest == 0u) && (s_part_count == 0u))
    {
        s_parts[0] = RUN_TRACK;
        s_part_count = 1u;
    }
    if (run_part_named_already(RUN_FLOOR) != 0)
    {
        inputs.floor_entropy = true;
    }
    // the floor is not among the parts named here, and they are distinct. With it they are at max RUN_PARTS
    if ((s_ingest == 0u) && inputs.floor_entropy && (run_part_named_already(RUN_FLOOR) == 0))
    {
        EMBED_CALL(memor.move_up, MemoriaCfg, .dst = &s_parts[1], .src = &s_parts[0],
                   .bytes = (embed_word)s_part_count * EMBED_SIZEOF(s_parts[0]));
        s_parts[0] = RUN_FLOOR;
        s_part_count += 1u;
    }
    // The parse only names the outputs (name_output), and a run that ends there changes no file. The command line has
    // no error at this place. The call probes each named output before the first write (probe_output)
    for (unsigned int output = 0u; output < RUN_OUTPUTS; output += 1u)
    {
        if (!probe_output(&inputs, output))
        {
            return 2;
        }
    }
    // The cfg grows as write_cfg writes it: the movable tier. Its one view, on the temporary tier, holds its bytes for
    // the run until the text ends
    PlatformText effective;
    platform_text_begun(&effective, CFG_TEXT_BYTES, platform_place_g_program_owner, PLATFORM_TIER_MOVABLE);
    const char *const effective_bytes =
        write_cfg(&rules, &inputs, &effective) ? platform_text_bytes(&effective) : EMBED_NULL;
    if (effective_bytes == EMBED_NULL)
    {
        platform_text_ended(&effective);
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  could not write the effective .cfg");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 2;
    }
    rules.cfg_text = effective_bytes;
    rules.cfg_length = (embed_word)platform_text_size(&effective);
    rules.floor_entropy = inputs.floor_entropy;
    PlatformFile *const cfg_file = cfg_out ? platform_file_open(cfg_out, "wb") : EMBED_NULL;
    if (cfg_out &&
        (!cfg_file || (platform_file_write_items(rules.cfg_text, 1u, rules.cfg_length, cfg_file) != rules.cfg_length)))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  could not write ");
            mmgr_line_put(&engine_note.line, cfg_out);
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 2;
    }
    cfg_file ? (void)platform_file_close(cfg_file) : (void)0;
    // then the outputs open (open_output) in their order, the nodes and the submission last
    for (unsigned int output = 0u; output < RUN_OUTPUTS; output += 1u)
    {
        if (!open_output(&rules, &inputs, output))
        {
            return 2;
        }
    }
    const char *const directory = inputs.set;
    // the context of the device comes before the first request of a job, and only where a part requests one
    unsigned int device_parts = 0u;
    for (unsigned int at = 0u; at < s_part_count; at += 1u)
    {
        device_parts += (run_part_host(s_parts[at]) == 0) ? 1u : 0u;
    }
    if ((s_ingest != 0u) || (device_parts != 0u))
    {
        // a pool that the device refuses stops the run before its first job
        if (!run_pool_taken(&inputs))
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  the device cannot meet the pool of the run, ");
            mmgr_line_decimal(&engine_note.line, s_run_pool, 1u);
            mmgr_line_put(&engine_note.line, " bytes");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
            return 2;
        }
    }
    else
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line,
                      "  every part named is a host part: no device job is requested, and no device context is made");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    if (s_ingest != 0u)
    {
        RunJob job;
        if (!run_job_submit("ingest", &rules, &inputs, RUN_INGEST_CELLS, &job))
        {
            return 2;
        }
        EngineError error;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
        EngineSetReport report;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &report, .bytes = EMBED_SIZEOF(report), .val = 0);
        report.samples =
            (EngineSampleRecord *)platform_cell_cleared((embed_word)inputs.count + 1u, EMBED_SIZEOF(EngineSampleRecord),
                                                        platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        const EngineIngestRequest ingest = {inputs.source, inputs.set,     inputs.samples, inputs.count,
                                            inputs.axes,   inputs.channel, &error,         &report};
        const long ingested = engine_ingest_set(&ingest);
        run_job_release("ingest", &job);
        engine_ingest_print(&ingest, platform_line_out());
        platform_line_out_ended();
        platform_cell_released(report.samples, platform_place_g_program_owner);
        if (ingested != 0L)
        {
            track_error_report("ingest", &error);
            return 2;
        }
        return 0;
    }
    const EngineSetRequest iapx = {directory, inputs.samples, inputs.count};
    int failures = 0;
    for (unsigned int at = 0u; (failures == 0) && (at < s_part_count); at += 1u)
    {
        const RunPart part = s_parts[at];
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  run ");
            mmgr_line_put(output_line, RUN_PART_NAMES[part]);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        RunJob job;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &job, .bytes = EMBED_SIZEOF(job), .val = 0);
        const int host = run_part_host(part);
        if ((host == 0) && !run_job_submit(RUN_PART_NAMES[part], &rules, &inputs, run_part_cells(part), &job))
        {
            failures = 1;
        }
        else if (part == RUN_SCHEDULE)
        {
            EngineError error;
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
            const ScheduleRequest schedule = {schedule_path,           directory,       inputs.samples, inputs.count,
                                              "cell_tracking.program", schedule_budget, &error};
            const int named = (schedule_path != EMBED_NULL) && (schedule_budget != 0ULL);
            failures = (named && (schedule_program(&schedule) != SCHEDULE_ERROR)) ? 0 : 1;
            if (!named)
            {
                EngineNote engine_note;
                engine_note_begun(&engine_note);
                mmgr_line_put(&engine_note.line,
                              "  run schedule: --plan names the file of the plan, and --budget gives "
                              "the bytes of the device that one stage can take");
                mmgr_line_ch(&engine_note.line, '\n');
                engine_note_written(&engine_note);
            }
            else if (failures != 0)
            {
                track_error_report("schedule", &error);
            }
        }
        else if (part == RUN_IAPX_PROVE)
        {
            EngineError error;
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
            EngineSetReport report;
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &report, .bytes = EMBED_SIZEOF(report), .val = 0);
            report.samples = (EngineSampleRecord *)platform_cell_cleared(
                (embed_word)inputs.count + 1u, EMBED_SIZEOF(EngineSampleRecord), platform_place_g_program_owner,
                PLATFORM_TIER_TEMPORARY);
            EngineSetRequest prove = iapx;
            prove.error = &error;
            prove.report = &report;
            failures = (engine_iapx_prove_set(&prove) == 0L) ? 0 : 1;
            engine_prove_print(&prove, platform_line_out());
            platform_line_out_ended();
            platform_cell_released(report.samples, platform_place_g_program_owner);
            if (failures != 0)
            {
                track_error_report("iapx prove", &error);
            }
        }
        else if ((part == RUN_ENTROPY) || (part == RUN_FLOOR))
        {
            EngineError error;
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
            EngineEntropySetRequest entropy = {iapx, (part == RUN_FLOOR) ? 1u : 0u};
            entropy.set.error = &error;
            failures = (engine_entropy_set(&entropy) == 0L) ? 0 : 1;
            if (failures != 0)
            {
                track_error_report("entropy", &error);
            }
        }
        else if (part == RUN_FLATTEN)
        {
            EngineError error;
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
            FlattenSetRequest flatten;
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &flatten, .bytes = EMBED_SIZEOF(flatten), .val = 0);
            flatten.set = directory;
            flatten.names = inputs.samples;
            flatten.count = inputs.count;
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = flatten.smooth_orders, .src = SMOOTH_ORDERS,
                       .bytes = EMBED_SIZEOF(flatten.smooth_orders));
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = flatten.background_orders, .src = BACKGROUND_ORDERS,
                       .bytes = EMBED_SIZEOF(flatten.background_orders));
            flatten.error = &error;
            failures = (flatten_set(&flatten) != 0) ? 0 : 1;
            if (failures != 0)
            {
                track_error_report("flatten", &error);
            }
        }
        else if (part == RUN_FINGERPRINT)
        {
            failures = run_fingerprint(&inputs);
        }
        else if (part == RUN_SCAN)
        {
            EngineError error;
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
            ScanRequest scan;
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &scan, .bytes = EMBED_SIZEOF(scan), .val = 0);
            scan.set = directory;
            scan.samples = inputs.samples;
            scan.count = inputs.count;
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = scan.smooth_orders, .src = SMOOTH_ORDERS,
                       .bytes = EMBED_SIZEOF(scan.smooth_orders));
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = scan.background_orders, .src = BACKGROUND_ORDERS,
                       .bytes = EMBED_SIZEOF(scan.background_orders));
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = scan.voxel_pm, .src = inputs.voxel_pm,
                       .bytes = EMBED_SIZEOF(scan.voxel_pm));
            scan.error = &error;
            failures = (scan_set(&scan) == 0L) ? 0 : 1;
            if (error.type != ENGINE_ERROR_NONE)
            {
                track_error_report("scan", &error);
            }
        }
        else if (part == RUN_FLICKER)
        {
            EngineError error;
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
            const NoiseSetRequest noise = {directory,
                                           inputs.samples,
                                           inputs.count,
                                           &error,
                                           track_noise_load,
                                           platform_place_g_program_owner,
                                           &TRACK_NOISE_SETTINGS};
            failures = (noise_flicker_set(&noise) == 0L) ? 0 : 1;
            if (failures != 0)
            {
                track_error_report("flicker", &error);
            }
        }
        else if (part == RUN_LINES)
        {
            EngineError error;
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
            const NoiseSetRequest noise = {directory,
                                           inputs.samples,
                                           inputs.count,
                                           &error,
                                           track_noise_load,
                                           platform_place_g_program_owner,
                                           &TRACK_NOISE_SETTINGS};
            failures = (noise_lines_set(&noise) == 0L) ? 0 : 1;
            if (failures != 0)
            {
                track_error_report("lines", &error);
            }
        }
        else if (part == RUN_NEIGHBORS)
        {
            EngineError error;
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
            const NoiseSetRequest noise = {directory,
                                           inputs.samples,
                                           inputs.count,
                                           &error,
                                           track_noise_load,
                                           platform_place_g_program_owner,
                                           &TRACK_NOISE_SETTINGS};
            failures = (noise_neighbors_set(&noise) == 0L) ? 0 : 1;
            if (failures != 0)
            {
                track_error_report("neighbors", &error);
            }
        }
        else if (part == RUN_CLIPS)
        {
            EngineError error;
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
            const NoiseSetRequest noise = {directory,
                                           inputs.samples,
                                           inputs.count,
                                           &error,
                                           track_noise_load,
                                           platform_place_g_program_owner,
                                           &TRACK_NOISE_SETTINGS};
            failures = (noise_clips_set(&noise) == 0L) ? 0 : 1;
            if (failures != 0)
            {
                track_error_report("clips", &error);
            }
        }
        else if (part == RUN_PIXELS)
        {
            EngineError error;
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
            const NoiseSetRequest noise = {directory,
                                           inputs.samples,
                                           inputs.count,
                                           &error,
                                           track_noise_load,
                                           platform_place_g_program_owner,
                                           &TRACK_NOISE_SETTINGS};
            failures = (noise_pixels_set(&noise) == 0L) ? 0 : 1;
            if (failures != 0)
            {
                track_error_report("pixels", &error);
            }
        }
        else if (part == RUN_MOMENTS)
        {
            EngineError error;
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
            const NoiseSetRequest noise = {directory,
                                           inputs.samples,
                                           inputs.count,
                                           &error,
                                           track_noise_load,
                                           platform_place_g_program_owner,
                                           &TRACK_NOISE_SETTINGS};
            failures = (noise_moments_set(&noise) == 0L) ? 0 : 1;
            if (failures != 0)
            {
                track_error_report("moments", &error);
            }
        }
        else if (part == RUN_SORT)
        {
            EngineError error;
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
            SortRequest links;
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &links, .bytes = EMBED_SIZEOF(links), .val = 0);
            links.set = directory;
            links.samples = inputs.samples;
            links.count = inputs.count;
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = links.voxel_pm, .src = inputs.voxel_pm,
                       .bytes = EMBED_SIZEOF(links.voxel_pm));
            links.error = &error;
            links.still = gate_still;
            links.first = cost_first;
            failures = (sort_link_set(&links) == 0L) ? 0 : 1;
            if (error.type != ENGINE_ERROR_NONE)
            {
                track_error_report("sort", &error);
            }
        }
        else if (part == RUN_OUTPUT)
        {
            const OutputRequest output = {directory,   inputs.samples,   inputs.count,
                                          rules.nodes, rules.submission, platform_file_output()};
            failures = (output_graph_set(&output) == 0L) ? 0 : 1;
        }
        else if (part == RUN_FACES)
        {
            const FacesRequest faces = {directory, inputs.samples, inputs.count, platform_file_output()};
            failures = (faces_find_set(&faces) == 0L) ? 0 : 1;
        }
        else
        {
            failures = run_track(&rules, &inputs);
        }
        if (job.client != EMBED_NULL)
        {
            run_job_release(RUN_PART_NAMES[part], &job);
        }
        if (failures != 0)
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  run ");
            mmgr_line_put(&engine_note.line, RUN_PART_NAMES[part]);
            mmgr_line_put(&engine_note.line, " failed; the parts after it do not run");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
    }
    if (rules.coherence != EMBED_NULL)
    {
        platform_file_close(rules.coherence);
    }
    if (rules.vis_index != EMBED_NULL)
    {
        platform_file_close(rules.vis_index);
    }
    if (rules.edges != EMBED_NULL)
    {
        platform_file_close(rules.edges);
    }
    // The nodes and the submission close with a check (output_close). A write or a close that fails loses rows, and the
    // run fails
    PlatformFile *const closing[2] = {rules.nodes, rules.submission};
    const unsigned int closing_outputs[2] = {6u, 7u};
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        if (output_close(closing[at], inputs.outputs[closing_outputs[at]]) == 0)
        {
            failures = 1;
        }
    }
    for (unsigned int index = 0u; index < inputs.count; index += 1u)
    {
        platform_cell_released(inputs.samples[index], platform_place_g_program_owner);
    }
    for (unsigned int index = 0u; index < RUN_OUTPUTS; index += 1u)
    {
        platform_cell_released(inputs.outputs[index], platform_place_g_program_owner);
    }
    platform_cell_released(inputs.samples, platform_place_g_program_owner);
    platform_cell_released(inputs.source, platform_place_g_program_owner);
    platform_cell_released(inputs.set, platform_place_g_program_owner);
    platform_cell_released(inputs.axes, platform_place_g_program_owner);
    platform_cell_released(inputs.species, platform_place_g_program_owner);
    platform_cell_released(inputs.view, platform_place_g_program_owner);
    platform_text_ended(&effective);
    return (failures == 0) ? 0 : 1;
}
