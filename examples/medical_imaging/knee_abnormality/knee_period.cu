// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
//
// The knee's period pass over sealed sets:
//   - the pass groups series by exact extent, and each group keeps its own null top per axis.
//   - a group of N series has rank * N axes, and its draws D are the least with D + 1 > rank * N: D = rank * N.
//   - draw k uses series k mod N of its group, in set order, seeded by the root of that series and k (period_draw).
//   - the top of each axis is the strongest null height over the D draws of the group. `period_read` reads every series
//     against the tops of its group, with no draws of its own.
// Every load, every draw and every read is one job on the device's tessera daemon. The pass writes the draws and
// readings as they finish. A stopped pass resumes from its files.
//
//   `knee_period --out <dir> <set> [<set> ...]`
//   `knee_period ingest --source <zip> --set <dir> --list <file>`  (knee_ingest below)
//   `knee_period flatten --readings <periods.tsv> --set <dir> [--list <file>]`
//   `knee_period spacing --set <dir> --out <spacing.tsv>`
//   `knee_period ladder --readings <periods.tsv> --spacing <spacing.tsv> --set <dir>`
//                      `--out <ladder.tsv> [--bodies <dir>] [--list <file>]`
#include "base/error_frame/error_note.h"
#include "codecs/tower/tower_device.h"
#include "platform/platform.h"
#include "body_overlap.h"
#include "compression.h"
#include "cycle.h"
#include "dicom.h"
#include "embed_types.h"
#include "engine.h"
#include "flatten.h"
#include "heaviest_matching.h"
#include "obsignatio.h"
#include "period.h"
#include "tessera.h"
#include "tower.h"

#include "platform/platform_device.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

#define KNEE_RANK 3u

// The cells of the process. The archive's central directory takes 233,481,234 bytes by itself. Beside it, one series
// holds its member span, its lanes, its coefficients and its side bytes, near 1 GiB at the largest. The archive does
// not open in the 64 MiB of the default
extern "C" unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 32u;
}

#define KNEE_GRACE_MICROSECONDS 2000000ULL
#define KNEE_SWEEP_MICROSECONDS 20000ULL

// The most bytes that a header or a line of a written file holds. A text past it is a refusal
#define KNEE_TEXT_BYTES (1ULL << 20u)

// The most bytes of a series name in a record, with its terminator. A name past it is a refusal
#define KNEE_NAME_BYTES 256u

typedef struct
{
    const char *set;
    char *name;
    unsigned long long extent[4];
    unsigned int group;
    unsigned long long place;
} KneeSeries;

typedef struct
{
    unsigned long long extent[4];
    unsigned long long count;
    unsigned long long draws;
    PeriodMargin top[KNEE_RANK];
    unsigned long long drawn;
} KneeGroup;

typedef struct
{
    TesseraClient *client;
    TesseraTicket ticket;
    unsigned long long whole;
} KneeJob;

// how long a job waits for room on the device before the run gives the device up; 0 waits until it fits
static unsigned long long s_waiting = 0ULL;

// set where a job did not go through: the daemon refused it, it found no room in time, or it lost the room it reserved
static int s_refused = 0;

// set where the run counts the declaration of every job from its own buffers. The run confirms a job on its declaration
// where it tracks the job over the last peak of its signum
static int s_confirming = 0;

static unsigned long long knee_now_microseconds(void)
{
    return platform_clock_ns() / 1000ULL;
}

// The lines of a file, read one time into one cell. A NUL replaces the line feed of each line, and a carriage return
// before it. `lines` points into `bytes`, and knee_lines_released gives both cells back
typedef struct
{
    char *bytes;
    char **lines;
    embed_word count;
} KneeLines;

static void knee_lines_released(KneeLines *read)
{
    platform_cell_released(read->lines, platform_place_g_program_owner);
    platform_cell_released(read->bytes, platform_place_g_program_owner);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = read, .bytes = EMBED_SIZEOF(*read), .val = 0);
}

// The file at `path` read into `read`, its cells on `tier`. The call counts the lines first, and the lines take their
// cell one time at that count. 1, or 0 where the file does not read or a cell does not fit
static int knee_lines_read(const char *path, int tier, KneeLines *read)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = read, .bytes = EMBED_SIZEOF(*read), .val = 0);
    unsigned long long size = 0ULL;
    if (!platform_file_size(path, &size))
    {
        return 0;
    }
    read->bytes = (char *)platform_cell_taken(size + 1ULL, platform_place_g_program_owner, tier);
    unsigned long long got = 0ULL;
    if ((read->bytes == EMBED_NULL) ||
        ((size != 0ULL) && (!platform_file_read(path, read->bytes, size, &got) || (got != size))))
    {
        knee_lines_released(read);
        return 0;
    }
    read->bytes[size] = '\0';
    embed_word count = 0u;
    for (embed_word at = 0u; at < (embed_word)size;)
    {
        const char *const newline = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = &read->bytes[at],
                                               .cap = (embed_word)size - at, .byte = '\n');
        // a line ends at or past its start
        const embed_word end = (newline != EMBED_NULL) ? (embed_word)(newline - read->bytes) : (embed_word)size;
        count += 1u;
        at = end + 1u;
    }
    read->lines = (char **)platform_cell_taken(((unsigned long long)count + 1ULL) * EMBED_SIZEOF(char *),
                                               platform_place_g_program_owner, tier);
    if (read->lines == EMBED_NULL)
    {
        knee_lines_released(read);
        return 0;
    }
    for (embed_word at = 0u; at < (embed_word)size;)
    {
        const char *const newline = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = &read->bytes[at],
                                               .cap = (embed_word)size - at, .byte = '\n');
        // a line ends at or past its start
        const embed_word end = (newline != EMBED_NULL) ? (embed_word)(newline - read->bytes) : (embed_word)size;
        read->bytes[end] = '\0';
        if ((end > at) && (read->bytes[end - 1u] == '\r'))
        {
            read->bytes[end - 1u] = '\0';
        }
        read->lines[read->count] = &read->bytes[at];
        read->count += 1u;
        at = end + 1u;
    }
    return 1;
}

// the bytes of the pool of the device, which the process takes once, before its first job
static unsigned long long s_knee_pool = 0ULL;

// The pool of the device sized for the run, and taken: the default bytes and the `largest` bytes that a job of the run
// needs. The default holds what no count names. 1, or 0 with the reason said where the device cannot meet the pool
static int knee_pool_taken(unsigned long long largest)
{
    s_knee_pool = PLATFORM_DEVICE_POOL_BYTES + largest;
    if (platform_device_pool_declared(s_knee_pool) && platform_device_storage_taken())
    {
        return 1;
    }
    EngineNote engine_note;
    engine_note_begun(&engine_note);
    mmgr_line_put(&engine_note.line, "  the device cannot meet the pool of the run, ");
    mmgr_line_decimal(&engine_note.line, s_knee_pool, 1u);
    mmgr_line_put(&engine_note.line, " bytes");
    mmgr_line_ch(&engine_note.line, '\n');
    engine_note_written(&engine_note);
    return 0;
}

static int knee_job_submit(const char *type, const unsigned long long *shape, unsigned long long declared, KneeJob *job)
{
    // the signum is the job's type and the lattice's shape: jobs alike in what they allocate share a tracked peak
    EMBED_CALL(memor.set, MemoriaCfg, .dst = job, .bytes = EMBED_SIZEOF(*job), .val = 0);
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    // A program that reaches no device runs its job on the host's processors: the engine lifts, codes and seals there.
    // The job names the host by a device of zero bytes, and declares one processor in place of the device's bytes
    int devices = 0;
    const int on_host = (platform_device_counted(&devices) == 0) || (devices == 0);
    PlatformDeviceIdentity properties;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &properties, .bytes = EMBED_SIZEOF(properties), .val = 0);
    if (!on_host && !platform_device_identity_read(&properties))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  tessera: ");
            mmgr_line_put(&engine_note.line, type);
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
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = type, .cap = PLATFORM_TEXT_TO_TERMINATOR) + 1u;
    const embed_word request_bytes = named + (KNEE_RANK * EMBED_SIZEOF(unsigned long long));
    unsigned char *const request =
        (unsigned char *)platform_cell_taken(request_bytes, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (request == EMBED_NULL)
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = request, .src = type, .bytes = named);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = request + named, .src = shape,
               .bytes = KNEE_RANK * EMBED_SIZEOF(unsigned long long));
    const ObsignatioSignumRequest signum = {
        request, request_bytes, EMBED_NULL, OBSIGNATIO_MODE_HASH, submit.signum.bytes, ENGINE_SIGNUM_BYTES, &error};
    const long hashed = obsignatio_signum(&signum);
    platform_cell_released(request, platform_place_g_program_owner);
    if ((hashed != 0L) || (declared == 0ULL))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  tessera: ");
            mmgr_line_put(&engine_note.line, type);
            mmgr_line_put(&engine_note.line, ": no job could be requested");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 0;
    }
    if (!on_host && (declared > s_knee_pool))
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "  tessera: ");
        mmgr_line_put(&engine_note.line, type);
        mmgr_line_put(&engine_note.line, " needs ");
        mmgr_line_decimal(&engine_note.line, declared, 1u);
        mmgr_line_put(&engine_note.line, " bytes on the device, and the pool of the run holds ");
        mmgr_line_decimal(&engine_note.line, s_knee_pool, 1u);
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
        return 0;
    }
    // the process already holds its pool. The job thus asks for no bytes past what the daemon measures
    submit.declared = on_host ? TESSERA_HOST_PROCESSOR : 0ULL;
    submit.grace_microseconds = KNEE_GRACE_MICROSECONDS;
    submit.sweep_microseconds = KNEE_SWEEP_MICROSECONDS;
    submit.error = &error;
    submit.waiting_microseconds = s_waiting;
    if (tessera_job_submit(&submit, &job->client, &job->ticket) != 0L)
    {
        s_refused = 1;
        if ((s_waiting != 0ULL) && (job->ticket.waited >= s_waiting))
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  tessera: ");
            mmgr_line_put(&engine_note.line, type);
            mmgr_line_put(&engine_note.line, " found no room for ");
            mmgr_line_decimal(&engine_note.line, on_host ? declared : s_knee_pool, 1u);
            mmgr_line_put(&engine_note.line, " device bytes in ");
            mmgr_line_decimal(&engine_note.line, s_waiting / 1000000ULL, 1u);
            mmgr_line_put(&engine_note.line, " s, and gives the device up");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        else
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  tessera: ");
            mmgr_line_put(&engine_note.line, type);
            mmgr_line_put(&engine_note.line, ": the system's tessera daemon did not take the job");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 0;
    }
    if (job->ticket.over_budget != 0u)
    {
        // the run counts a declaration from the job's own buffers, and confirms it where it tracks the job over the
        // last peak of its signum
        const long answered = (s_confirming != 0) ? tessera_job_override(job->client, &job->ticket, &error)
                                                  : tessera_job_wait(job->client, &job->ticket, &error);
        if ((answered != 0L) || (job->ticket.lost != 0u))
        {
            s_refused = 1;
            {
                EngineNote engine_note;
                engine_note_begun(&engine_note);
                mmgr_line_put(&engine_note.line, "  tessera: ");
                mmgr_line_put(&engine_note.line, type);
                mmgr_line_put(&engine_note.line, " was reserved past its grace time and lost (ticket in ");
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
    job->whole = submit.declared + job->ticket.located;
    return 1;
}

static int knee_job_release(const char *type, KneeJob *job)
{
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    if ((job->client == EMBED_NULL) || (tessera_job_release(job->client, &job->ticket, &error) != 0L))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  tessera: ");
            mmgr_line_put(&engine_note.line, type);
            mmgr_line_put(&engine_note.line, " did not release");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 0;
    }
    job->client = EMBED_NULL;
    if (job->ticket.last_peak > job->whole)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  tessera: ");
        mmgr_line_put(output_line, type);
        mmgr_line_put(output_line, " peaked at ");
        mmgr_line_decimal(output_line, job->ticket.last_peak, 1u);
        mmgr_line_put(output_line, " bytes, over the ");
        mmgr_line_decimal(output_line, job->whole, 1u);
        mmgr_line_put(output_line, " it held as it requested");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return 1;
}

static void knee_shape(const KneeSeries *series, unsigned long long shape[KNEE_RANK])
{
    for (unsigned int axis = 0u; axis < KNEE_RANK; axis += 1u)
    {
        shape[axis] = series->extent[axis + 1u];
    }
}

// the bytes of a file, 0 where it does not open
static unsigned long long knee_file_bytes(const char *path)
{
    PlatformFile *const file = platform_file_open(path, "rb");
    if (file == EMBED_NULL)
    {
        return 0ULL;
    }
    const long long end =
        (platform_file_seek(file, 0LL, PLATFORM_FILE_FROM_END) == 0) ? platform_file_tell(file) : -1LL;
    platform_file_close(file);
    // a file's length is not negative where the call reported it
    return (end > 0LL) ? (unsigned long long)end : 0ULL;
}

static unsigned long long knee_allocation_bytes(unsigned long long bytes);

// The device bytes of the load of a series' crystal. They are the lower of its lattice, the chunk offsets, the stream
// and the leaves of its seal. The stream is at max the bytes of the crystal file. 0 where the file does not open
static unsigned long long knee_load_bytes(const KneeSeries *series)
{
    unsigned long long shape[KNEE_RANK];
    knee_shape(series, shape);
    const unsigned long long lanes = shape[0] * shape[1] * shape[2];
    char path[ENGINE_PATH_CAPACITY];
    const unsigned long long file_bytes =
        engine_sample_path(path, EMBED_SIZEOF(path), series->set, series->name, ".kcr") ? knee_file_bytes(path) : 0ULL;
    // the stream is at max the bits of the file, and each chunk of the seal is COMPRESSION_CONTEXT_CHUNK_BITS of it
    const unsigned long long chunks =
        ((file_bytes * 8ULL) + COMPRESSION_CONTEXT_CHUNK_BITS - 1ULL) / COMPRESSION_CONTEXT_CHUNK_BITS;
    const unsigned long long stream = knee_allocation_bytes(file_bytes + EMBED_SIZEOF(unsigned int));
    const unsigned long long seal = knee_allocation_bytes(chunks * EMBED_SIZEOF(unsigned long long)) + stream +
                                    knee_allocation_bytes(chunks * EMBED_SIZEOF(EngineSignum));
    return (file_bytes == 0ULL) ? 0ULL : (tower_job_bytes(lanes, 0) + stream + seal);
}

// a series' crystal, lowered and proved against its seal, as one job of knee_load_bytes. `side` takes its side bytes
// where it is not EMBED_NULL
static unsigned short *knee_load(const KneeSeries *series, EngineSignum *root, EngineSideBytes *side)
{
    unsigned long long shape[KNEE_RANK];
    knee_shape(series, shape);
    const unsigned long long declared = knee_load_bytes(series);
    if (declared == 0ULL)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  ");
            mmgr_line_put(&engine_note.line, series->name);
            mmgr_line_put(&engine_note.line, ": its crystal did not open");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return EMBED_NULL;
    }
    KneeJob job;
    if (!knee_job_submit("knee crystal load", shape, declared, &job))
    {
        return EMBED_NULL;
    }
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    unsigned long long extent[4] = {0ULL, 0ULL, 0ULL, 0ULL};
    unsigned short *volume = EMBED_NULL;
    const long loaded = engine_iapx_load(series->set, series->name, extent, &volume, root, side, &error);
    // the tower's and the coder's pools go with the job: the process allocates nothing on the device between jobs
    engine_resident_release();
    const int released = knee_job_release("knee crystal load", &job);
    if ((loaded != 0L) || !released ||
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = extent, .other = series->extent, .bytes = EMBED_SIZEOF(extent)) != 0))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  ");
            mmgr_line_put(&engine_note.line, series->name);
            mmgr_line_put(&engine_note.line, ": the crystal did not load (type ");
            mmgr_line_decimal(&engine_note.line, error.type, 1u);
            mmgr_line_put(&engine_note.line, ", module ");
            mmgr_line_decimal(&engine_note.line, error.module, 1u);
            mmgr_line_put(&engine_note.line, ", site ");
            mmgr_line_decimal(&engine_note.line, error.site, 1u);
            mmgr_line_put(&engine_note.line, ")");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        platform_cell_released(volume, platform_place_g_program_owner);
        if ((loaded == 0L) && (side != EMBED_NULL))
        {
            engine_side_release(side);
        }
        return EMBED_NULL;
    }
    return volume;
}

static unsigned long long knee_allocation_bytes(unsigned long long bytes)
{
    return platform_cell_bytes(bytes);
}

// the device bytes of one period call on this shape. The lanes have a cell of their own. The pool of the period holds
// that many voxels and lags
static unsigned long long knee_period_bytes(const unsigned long long shape[KNEE_RANK])
{
    const unsigned long long voxels = shape[0] * shape[1] * shape[2];
    return knee_allocation_bytes(voxels * EMBED_SIZEOF(unsigned short)) +
           period_reserve_bytes(voxels, period_agreement_entries(KNEE_RANK, shape));
}

typedef struct
{
    PeriodMargin heights[KNEE_RANK];
    PeriodMeasurement reading;
    unsigned long long microseconds;
} KneeCall;

// one period call as one job: the lanes go up, the call runs, and the job frees the lanes
static int knee_period_call(const KneeSeries *series, const unsigned short *volume, const EngineSignum *root,
                            const char *type, unsigned long long draw, const PeriodMargin *null_top, KneeCall *call)
{
    unsigned long long shape[KNEE_RANK];
    knee_shape(series, shape);
    const unsigned long long voxels = shape[0] * shape[1] * shape[2];
    KneeJob job;
    if (!knee_job_submit(type, shape, knee_period_bytes(shape), &job))
    {
        return 0;
    }
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    unsigned short *device_lanes = EMBED_NULL;
    int good = (platform_device_room_taken((embed_word)voxels * EMBED_SIZEOF(unsigned short),
                                           platform_place_g_program_owner, 1, (void **)&device_lanes)) &&
               (platform_device_crossed_into(device_lanes, volume, (embed_word)voxels * EMBED_SIZEOF(unsigned short)));
    PeriodRequest request;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &request, .bytes = EMBED_SIZEOF(request), .val = 0);
    request.lanes = device_lanes;
    request.rank = KNEE_RANK;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = request.extent, .src = shape, .bytes = EMBED_SIZEOF(shape));
    request.content = *root;
    request.null_top = null_top;
    request.measurement = &call->reading;
    request.error = &error;
    const unsigned long long started = knee_now_microseconds();
    if (good)
    {
        good = (null_top == EMBED_NULL) ? (period_draw(&request, draw, call->heights) == 0L)
                                        : (period_read(&request) == 0L);
    }
    call->microseconds = knee_now_microseconds() - started;
    platform_device_given(device_lanes, platform_place_g_program_owner);
    const int released = knee_job_release(type, &job);
    if (!good)
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "  ");
        mmgr_line_put(&engine_note.line, series->name);
        mmgr_line_put(&engine_note.line, ": ");
        mmgr_line_put(&engine_note.line, type);
        mmgr_line_put(&engine_note.line, " refused (type ");
        mmgr_line_decimal(&engine_note.line, error.type, 1u);
        mmgr_line_put(&engine_note.line, ", module ");
        mmgr_line_decimal(&engine_note.line, error.module, 1u);
        mmgr_line_put(&engine_note.line, ", site ");
        mmgr_line_decimal(&engine_note.line, error.site, 1u);
        mmgr_line_put(&engine_note.line, ")");
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
    }
    return good && released;
}

// The header of the series and its groups, written at the end of `text`. 1, or 0 where the text is full
static int knee_header(PlatformText *text, unsigned long long series, const KneeGroup *groups, unsigned int group_count)
{
    VerbaLinea *const line = &text->line;
    mmgr_line_put(line, "# series ");
    mmgr_line_decimal(line, series, 1u);
    mmgr_line_put(line, " groups ");
    mmgr_line_decimal(line, group_count, 1u);
    mmgr_line_put(line, " rank ");
    mmgr_line_decimal(line, KNEE_RANK, 1u);
    mmgr_line_ch(line, '\n');
    for (unsigned int group = 0u; group < group_count; group += 1u)
    {
        mmgr_line_put(line, "# group ");
        mmgr_line_decimal(line, group, 1u);
        mmgr_line_put(line, " extent ");
        for (unsigned int axis = 0u; axis < 4u; axis += 1u)
        {
            mmgr_line_decimal(line, groups[group].extent[axis], 1u);
            mmgr_line_put(line, (axis < 3u) ? " " : " series ");
        }
        mmgr_line_decimal(line, groups[group].count, 1u);
        mmgr_line_put(line, " draws ");
        mmgr_line_decimal(line, groups[group].draws, 1u);
        mmgr_line_ch(line, '\n');
    }
    return mmgr_line_ok(line) != 0;
}

// The lines of a list that name a series, in place at the start of the lines, with the empty lines left out
static void knee_named_lines(KneeLines *kept)
{
    embed_word named = 0u;
    for (embed_word at = 0u; at < kept->count; at += 1u)
    {
        kept->lines[named] = kept->lines[at];
        named += (kept->lines[at][0] != '\0') ? 1u : 0u;
    }
    kept->count = named;
}

// The lines of a table that hold a record, in place at the start of the lines. The call leaves out the empty lines
// and the comment lines. The count of the records
static embed_word knee_record_lines(KneeLines *kept)
{
    embed_word records = 0u;
    for (embed_word at = 0u; at < kept->count; at += 1u)
    {
        kept->lines[records] = kept->lines[at];
        records += ((kept->lines[at][0] != '\0') && (kept->lines[at][0] != '#')) ? 1u : 0u;
    }
    kept->count = records;
    return records;
}

// `name` copied into `into` with its terminator. 1, or 0 with a note where the name passes KNEE_NAME_BYTES
static int knee_name_copied(char into[KNEE_NAME_BYTES], const char *name)
{
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = KNEE_NAME_BYTES);
    if (length >= KNEE_NAME_BYTES)
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "  a series name passes the bound of a name: ");
        mmgr_line_put(&engine_note.line, name);
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = into, .src = name, .bytes = length + 1u);
    return 1;
}

// the run keeps a written file only when its header is this run's, line for line. Otherwise other groups made its
// lines, and the run refuses and mixes none of them. `kept` holds the body lines of the file on `tier`, and the caller
// gives them back with knee_lines_released.
static int knee_resume(const char *path, PlatformText *header, int tier, KneeLines *kept, int *existed)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = kept, .bytes = EMBED_SIZEOF(*kept), .val = 0);
    unsigned long long file_bytes = 0ULL;
    *existed = platform_file_size(path, &file_bytes) != 0;
    if (*existed == 0)
    {
        return 1;
    }
    if (!knee_lines_read(path, tier, kept))
    {
        return 0;
    }
    PlatformText seen;
    platform_text_begun(&seen, KNEE_TEXT_BYTES, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    embed_word body = 0u;
    for (embed_word at = 0u; at < kept->count; at += 1u)
    {
        char *const line = kept->lines[at];
        if (line[0] == '#')
        {
            mmgr_line_put(&seen.line, line);
            mmgr_line_ch(&seen.line, '\n');
        }
        else
        {
            kept->lines[body] = line;
            body += 1u;
        }
    }
    kept->count = body;
    int good = mmgr_line_ok(&seen.line) != 0;
    const unsigned long long size = platform_text_size(header);
    const char *const seen_bytes = good ? platform_text_bytes(&seen) : EMBED_NULL;
    const char *const header_bytes = good ? platform_text_bytes(header) : EMBED_NULL;
    if (good &&
        ((seen_bytes == EMBED_NULL) || (header_bytes == EMBED_NULL) || (platform_text_size(&seen) != size) ||
         (EMBED_CALL(memor.cmp, MemoriaCfg, .src = seen_bytes, .other = header_bytes, .bytes = (embed_word)size) != 0)))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  ");
            mmgr_line_put(&engine_note.line, path);
            mmgr_line_put(&engine_note.line, " was written under other groups or tops; move it aside to start again");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        good = 0;
    }
    platform_text_ended(&seen);
    if (good == 0)
    {
        knee_lines_released(kept);
    }
    return good;
}

typedef int (*KneeLineTake)(const char *line, void *context);

// knee_resume with each body line passed to `take`. The lines go back before the call returns: the temporary tier
static int knee_resume_taken(const char *path, PlatformText *header, KneeLineTake take, void *context, int *existed)
{
    KneeLines kept;
    int good = knee_resume(path, header, PLATFORM_TIER_TEMPORARY, &kept, existed);
    for (embed_word at = 0u; good && (at < kept.count); at += 1u)
    {
        good = take(kept.lines[at], context);
    }
    knee_lines_released(&kept);
    return good;
}

// Two names ordered by the first byte where they differ, as unsigned bytes. The compare reads the shorter name and
// its terminator. A name that is a prefix of the other then comes first. Less than 0, 0 or more than 0
static int knee_names_ordered(const char *left, const char *right)
{
    const embed_word left_length =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = left, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    const embed_word right_length =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = right, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    const embed_word shorter = (left_length < right_length) ? left_length : right_length;
    // Explicit cast takes the sign of the first difference, a byte apart at most, as an int
    return (int)EMBED_CALL(memor.cmp, MemoriaCfg, .src = left, .other = right, .bytes = shorter + 1u);
}

static int knee_name_order(const void *one, const void *other)
{
    const KneeSeries *const *const left = (const KneeSeries *const *)one;
    const KneeSeries *const *const right = (const KneeSeries *const *)other;
    return knee_names_ordered((*left)->name, (*right)->name);
}

typedef struct
{
    KneeSeries *series;
    KneeSeries **by_name;
    unsigned long long count;
    KneeGroup *groups;
    unsigned char *done;
} KneeRun;

// the names that one set lists, and their count
typedef struct
{
    char **names;
    unsigned int count;
} KneeListing;

static KneeSeries *knee_find(const KneeRun *run, const char *name)
{
    KneeSeries key;
    key.name = (char *)name;
    KneeSeries *const wanted = &key;
    KneeSeries **const found = (KneeSeries **)platform_sorted_found(&wanted, run->by_name, (embed_word)run->count,
                                                                    EMBED_SIZEOF(KneeSeries *), knee_name_order);
    return (found != EMBED_NULL) ? *found : EMBED_NULL;
}

static int knee_parse_margin(const char *text, PeriodMargin *margin, const char **after)
{
    char *end = EMBED_NULL;
    margin->numerator = (unsigned long long)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = text,
                                                       .end = (const char **)(&end), .base = 10);
    if ((end == text) || (*end != '/'))
    {
        return 0;
    }
    const char *const denominator = end + 1;
    margin->denominator = (unsigned long long)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = denominator,
                                                         .end = (const char **)(&end), .base = 10);
    *after = end;
    return end != denominator;
}

// the tops retain the strongest height per axis. One group's heights on an axis share their denominator, the pairs at
// every lag, and the numerators compare exactly
static int knee_fold(KneeGroup *group, const PeriodMargin heights[KNEE_RANK])
{
    for (unsigned int axis = 0u; axis < KNEE_RANK; axis += 1u)
    {
        if ((group->drawn != 0ULL) && (group->top[axis].denominator != heights[axis].denominator))
        {
            {
                EngineNote engine_note;
                engine_note_begun(&engine_note);
                mmgr_line_put(&engine_note.line, "  a group's heights on axis ");
                mmgr_line_decimal(&engine_note.line, axis, 1u);
                mmgr_line_put(&engine_note.line, " differ in their pairs (");
                mmgr_line_decimal(&engine_note.line, group->top[axis].denominator, 1u);
                mmgr_line_put(&engine_note.line, " against ");
                mmgr_line_decimal(&engine_note.line, heights[axis].denominator, 1u);
                mmgr_line_put(&engine_note.line, ")");
                mmgr_line_ch(&engine_note.line, '\n');
                engine_note_written(&engine_note);
            }
            return 0;
        }
        group->top[axis].denominator = heights[axis].denominator;
        const unsigned long long top = group->top[axis].numerator;
        group->top[axis].numerator = (heights[axis].numerator > top) ? heights[axis].numerator : top;
    }
    group->drawn += 1ULL;
    return 1;
}

// a draw line: series, k, then each axis's height as numerator/denominator, then the call's microseconds
static int knee_take_draw(const char *line, void *context)
{
    KneeRun *const run = (KneeRun *)context;
    const char *const tab =
        EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '\t');
    if (tab == EMBED_NULL)
    {
        return 0;
    }
    char *const name = (char *)platform_cell_taken((embed_word)(tab - line) + 1u, platform_place_g_program_owner,
                                                   PLATFORM_TIER_TEMPORARY);
    if (name == EMBED_NULL)
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = name, .src = line, .bytes = (embed_word)(tab - line));
    name[tab - line] = '\0';
    KneeSeries *const series = knee_find(run, name);
    platform_cell_released(name, platform_place_g_program_owner);
    char *end = EMBED_NULL;
    const unsigned long long draw = (unsigned long long)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = tab + 1,
                                                                   .end = (const char **)(&end), .base = 10);
    PeriodMargin heights[KNEE_RANK];
    const char *at = end;
    int good = (series != EMBED_NULL) && (end != (tab + 1));
    for (unsigned int axis = 0u; good && (axis < KNEE_RANK); axis += 1u)
    {
        good = (*at == '\t') && knee_parse_margin(at + 1, &heights[axis], &at);
    }
    KneeGroup *const group = good ? &run->groups[series->group] : EMBED_NULL;
    good = good && (draw < group->draws) && ((draw % group->count) == series->place);
    const unsigned long long turn = good ? (draw / group->count) : 0ULL;
    const unsigned long long index = good ? ((unsigned long long)(series - run->series) * KNEE_RANK) + turn : 0ULL;
    good = good && (run->done[index] == 0u);
    if (!good)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  a draw line does not fit this run's groups: ");
            mmgr_line_put(&engine_note.line, line);
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 0;
    }
    run->done[index] = 1u;
    return knee_fold(group, heights);
}

// a reading line starts with its series, and the rest stays as written
static int knee_take_reading(const char *line, void *context)
{
    KneeRun *const run = (KneeRun *)context;
    const char *const tab =
        EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '\t');
    if (tab == EMBED_NULL)
    {
        return 0;
    }
    char *const name = (char *)platform_cell_taken((embed_word)(tab - line) + 1u, platform_place_g_program_owner,
                                                   PLATFORM_TIER_TEMPORARY);
    if (name == EMBED_NULL)
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = name, .src = line, .bytes = (embed_word)(tab - line));
    name[tab - line] = '\0';
    KneeSeries *const series = knee_find(run, name);
    platform_cell_released(name, platform_place_g_program_owner);
    if ((series == EMBED_NULL) || (run->done[series - run->series] != 0u))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  a reading line does not fit this run's series: ");
            mmgr_line_put(&engine_note.line, line);
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 0;
    }
    run->done[series - run->series] = 1u;
    return 1;
}

// The bytes of `text` written whole to `file`. 1, or 0 where the text is full, its bytes do not read or the write
// falls short
static int knee_text_written(PlatformText *text, PlatformFile *file)
{
    const unsigned long long size = platform_text_size(text);
    const char *const bytes = platform_text_bytes(text);
    return (mmgr_line_ok(&text->line) != 0) && (bytes != EMBED_NULL) &&
           (platform_file_write_items(bytes, 1u, (embed_word)size, file) == (embed_word)size);
}

// The path of `leaf` in `directory`, written into `path`. 1, or 0 where the path passes PLATFORM_PATH_BYTES
static int knee_path(char path[PLATFORM_PATH_BYTES], const char *directory, const char *leaf)
{
    VerbaLinea line = mmgr_line_over(path, PLATFORM_PATH_BYTES);
    mmgr_line_put(&line, directory);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, leaf);
    return mmgr_line_finish(&line) != 0u;
}

// the ingest: every series in the list, one a line, read from the source and sealed into the set as a crystal, one job
// each. The ingest keeps a series whose crystal head already reads as it is, and a stopped ingest resumes from the set.
//
// The ingest reports a series that does not ingest, and the next one runs. Where the device's daemon takes no job, the
// ingest stops at that series. The exit is 1 where any did not ingest. While the ingest seals one series, it reads the
// span of the source for the next one (engine_source_prefetch). A list in the order that the series lie in the source
// reads the source from start to end
//
//   `knee_period ingest --source <zip> --set <dir> --list <file>`
static int knee_ingest(int argc, char **argv)
{
    const char *source = EMBED_NULL;
    const char *set = EMBED_NULL;
    const char *list = EMBED_NULL;
    for (int at = 1; (at + 1) < argc; at += 2)
    {
        const char *const value = argv[at + 1];
        source = (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = argv[at], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                             .other = "--source", .ci = EMBED_FALSE))
                     ? value
                     : source;
        set = (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = argv[at], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                          .other = "--set", .ci = EMBED_FALSE))
                  ? value
                  : set;
        list = (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = argv[at], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                           .other = "--list", .ci = EMBED_FALSE))
                   ? value
                   : list;
    }
    unsigned long long list_bytes = 0ULL;
    if ((source == EMBED_NULL) || (set == EMBED_NULL) || (list == EMBED_NULL) || !platform_file_size(list, &list_bytes))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "usage: knee_period ingest --source <zip> --set <dir> --list <file>");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 2;
    }
    // the whole list, read once: the ingest knows the next series while it seals each one. The lines go back before
    // the ingest returns: the temporary tier
    KneeLines listed;
    const int ingest_ok = knee_lines_read(list, PLATFORM_TIER_TEMPORARY, &listed);
    knee_named_lines(&listed);
    if (!ingest_ok)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  ");
            mmgr_line_put(&engine_note.line, list);
            mmgr_line_put(&engine_note.line, ": no room to store the list");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 1;
    }
    // a host with no device ingests on its processors, and takes no pool of a device. The device answers who it is
    // before the program takes a pool
    PlatformDeviceIdentity identity;
    if (platform_device_identity_read(&identity))
    {
        unsigned long long largest = 0ULL;
        for (unsigned long long at = 0ULL; at < listed.count; at += 1ULL)
        {
            EngineError error;
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
            unsigned long long extent[4] = {0ULL, 0ULL, 0ULL, 0ULL};
            unsigned long long lanes = 0ULL;
            if ((engine_iapx_head(set, listed.lines[at], extent, &error) == 0L) ||
                (engine_source_lanes(source, listed.lines[at], &lanes, &error) != 0L))
            {
                // the loop below keeps a sealed series, and reports a series that does not read
                continue;
            }
            largest = (lanes > largest) ? lanes : largest;
        }
        engine_error_clear();
        if (!knee_pool_taken(tower_job_bytes(largest, 1)))
        {
            return 1;
        }
    }
    unsigned long long count = 0ULL;
    unsigned long long retained = 0ULL;
    unsigned long long sealed = 0ULL;
    unsigned long long failed = 0ULL;
    // the series whose span was last requested for ahead of it, past the list where none was
    unsigned long long queued_ahead = listed.count;
    for (unsigned long long at = 0ULL; at < listed.count; at += 1ULL)
    {
        char *const sample = listed.lines[at];
        count += 1ULL;
        EngineError error;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
        unsigned long long extent[4] = {0ULL, 0ULL, 0ULL, 0ULL};
        if (engine_iapx_head(set, sample, extent, &error) == 0L)
        {
            retained += 1ULL;
            continue;
        }
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
        // the ingest requests the span of this series where the last series did not request it. It also requests the
        // next series that is not yet sealed, behind it. The source then reads from one span into the next while the
        // ingest unpacks and seals each series
        EngineError ahead;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &ahead, .bytes = EMBED_SIZEOF(ahead), .val = 0);
        if (queued_ahead != at)
        {
            engine_source_prefetch(source, sample, &ahead);
        }
        for (unsigned long long next = at + 1ULL; next < listed.count; next += 1ULL)
        {
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &ahead, .bytes = EMBED_SIZEOF(ahead), .val = 0);
            unsigned long long next_extent[4] = {0ULL, 0ULL, 0ULL, 0ULL};
            if (engine_iapx_head(set, listed.lines[next], next_extent, &ahead) != 0L)
            {
                EMBED_CALL(memor.set, MemoriaCfg, .dst = &ahead, .bytes = EMBED_SIZEOF(ahead), .val = 0);
                engine_source_prefetch(source, listed.lines[next], &ahead);
                queued_ahead = next;
                break;
            }
        }
        unsigned long long lanes = 0ULL;
        const unsigned long long reading = knee_now_microseconds();
        int good = engine_source_lanes(source, sample, &lanes, &error) == 0L;
        const unsigned long long shape[KNEE_RANK] = {lanes, 0ULL, 0ULL};
        KneeJob job;
        const unsigned long long started_at = knee_now_microseconds();
        const int read = good;
        good = good && knee_job_submit("knee ingest", shape, tower_job_bytes(lanes, 1), &job);
        // the device's daemon takes no job from a later series either. The ingest stops, and a rerun resumes from the
        // set
        if (read && !good)
        {
            failed += 1ULL;
            {
                VerbaLinea *const output_line = platform_line_out();
                mmgr_line_put(output_line, "  ingest ");
                mmgr_line_decimal(output_line, count, 1u);
                mmgr_line_put(output_line, "  ");
                mmgr_line_put(output_line, sample);
                mmgr_line_put(output_line,
                              "  did not ingest: the device's daemon took no job, and the ingest stops here");
                mmgr_line_ch(output_line, '\n');
                platform_line_out_ended();
            }
            break;
        }
        const unsigned long long started = knee_now_microseconds();
        if (good)
        {
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
            EngineSampleRecord record;
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &record, .bytes = EMBED_SIZEOF(record), .val = 0);
            EngineSetReport report;
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &report, .bytes = EMBED_SIZEOF(report), .val = 0);
            report.samples = &record;
            char *const samples[1] = {sample};
            const EngineIngestRequest ingest = {source, set, samples, 1u, EMBED_NULL, 0u, &error, &report};
            good = (engine_ingest_set(&ingest) == 0L) && (report.sealed == 1ULL);
            good = knee_job_release("knee ingest", &job) && good;
        }
        const unsigned long long spent = knee_now_microseconds() - started;
        if (good)
        {
            sealed += 1ULL;
            {
                VerbaLinea *const output_line = platform_line_out();
                mmgr_line_put(output_line, "  ingest ");
                mmgr_line_decimal(output_line, count, 1u);
                mmgr_line_put(output_line, "  ");
                mmgr_line_put(output_line, sample);
                mmgr_line_put(output_line, "  ");
                mmgr_line_decimal(output_line, lanes, 1u);
                mmgr_line_put(output_line, " lanes  ");
                mmgr_line_decimal(output_line, spent, 1u);
                mmgr_line_put(output_line, " us  (read ");
                mmgr_line_decimal(output_line, started_at - reading, 1u);
                mmgr_line_put(output_line, " us, job requested ");
                mmgr_line_decimal(output_line, started - started_at, 1u);
                mmgr_line_put(output_line, " us)");
                mmgr_line_ch(output_line, '\n');
                platform_line_out_ended();
            }
        }
        else
        {
            failed += 1ULL;
            {
                EngineNote engine_note;
                engine_note_begun(&engine_note);
                mmgr_line_put(&engine_note.line, "  ");
                mmgr_line_put(&engine_note.line, sample);
                mmgr_line_put(&engine_note.line, " did not ingest (type ");
                mmgr_line_decimal(&engine_note.line, error.type, 1u);
                mmgr_line_put(&engine_note.line, ", module ");
                mmgr_line_decimal(&engine_note.line, error.module, 1u);
                mmgr_line_put(&engine_note.line, ", site ");
                mmgr_line_decimal(&engine_note.line, error.site, 1u);
                mmgr_line_put(&engine_note.line, ")");
                mmgr_line_ch(&engine_note.line, '\n');
                engine_note_written(&engine_note);
            }
            {
                VerbaLinea *const output_line = platform_line_out();
                mmgr_line_put(output_line, "  ingest ");
                mmgr_line_decimal(output_line, count, 1u);
                mmgr_line_put(output_line, "  ");
                mmgr_line_put(output_line, sample);
                mmgr_line_put(output_line, "  did not ingest");
                mmgr_line_ch(output_line, '\n');
                platform_line_out_ended();
            }
        }
    }
    knee_lines_released(&listed);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  the ingest is done: ");
        mmgr_line_decimal(output_line, count, 1u);
        mmgr_line_put(output_line, " series named, ");
        mmgr_line_decimal(output_line, retained, 1u);
        mmgr_line_put(output_line, " retained, ");
        mmgr_line_decimal(output_line, sealed, 1u);
        mmgr_line_put(output_line, " sealed, ");
        mmgr_line_decimal(output_line, failed, 1u);
        mmgr_line_put(output_line, " did not ingest");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return (failed == 0ULL) ? 0 : 1;
}

typedef struct
{
    char name[KNEE_NAME_BYTES];
    unsigned int period[KNEE_RANK];
} KneePeriod;

static int knee_period_order(const void *left, const void *right)
{
    return knee_names_ordered(((const KneePeriod *)left)->name, ((const KneePeriod *)right)->name);
}

// each series' P per axis from a pass's periods.tsv: the name, the group, then eight fields an axis with P first
static KneePeriod *knee_periods_read(const char *path, unsigned long long *count)
{
    *count = 0ULL;
    // The lines go back before this call returns: the temporary tier
    KneeLines read;
    int ok = knee_lines_read(path, PLATFORM_TIER_TEMPORARY, &read);
    const embed_word room = knee_record_lines(&read);
    // The periods last past this call until the caller gives them back. No call below the caller holds that life: the
    // persistent tier
    KneePeriod *const periods =
        ok ? (KneePeriod *)platform_cell_taken(((unsigned long long)room + 1ULL) * EMBED_SIZEOF(KneePeriod),
                                               platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT)
           : EMBED_NULL;
    ok = ok && (periods != EMBED_NULL);
    for (embed_word line_at = 0u; ok && (line_at < room); line_at += 1u)
    {
        char *const line = read.lines[line_at];
        KneePeriod *const period = &periods[*count];
        char *field = line;
        unsigned int at = 0u;
        while (ok && (field != EMBED_NULL))
        {
            // the tab of the field, reached through the field itself, which the loop writes
            const char *const found =
                EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = field, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '\t');
            char *const tab = (found != EMBED_NULL) ? &field[found - field] : EMBED_NULL;
            if (tab != EMBED_NULL)
            {
                *tab = '\0';
            }
            const unsigned int axis = (at >= 2u) ? ((at - 2u) / 8u) : KNEE_RANK;
            if ((axis < KNEE_RANK) && (((at - 2u) % 8u) == 0u))
            {
                char *end = EMBED_NULL;
                const unsigned long long value = (unsigned long long)EMBED_CALL(
                    cellul.to_ulong_in, TransfiguroCfg, .src = field, .end = (const char **)(&end), .base = 10);
                ok = (end != field) && (*end == '\0') && (value <= 0xFFFFFFFFULL);
                period->period[axis] = ok ? (unsigned int)value : 0u;
            }
            field = (tab != EMBED_NULL) ? (tab + 1) : EMBED_NULL;
            at += 1u;
        }
        ok = ok && (at >= (2u + (8u * KNEE_RANK)));
        if (!ok)
        {
            {
                EngineNote engine_note;
                engine_note_begun(&engine_note);
                mmgr_line_put(&engine_note.line, "  ");
                mmgr_line_put(&engine_note.line, path);
                mmgr_line_put(&engine_note.line,
                              ": a reading line does not contain a name, a group and P on each axis");
                mmgr_line_ch(&engine_note.line, '\n');
                engine_note_written(&engine_note);
            }
        }
        ok = ok && knee_name_copied(period->name, line);
        *count += ok ? 1ULL : 0ULL;
    }
    knee_lines_released(&read);
    if (!ok)
    {
        platform_cell_released(periods, platform_place_g_program_owner);
        *count = 0ULL;
        return EMBED_NULL;
    }
    {
        // the sort of MMgr, a merge through a temporary cell of every element
        void *const sort_scratch =
            platform_cell_taken((unsigned long long)((embed_word)*count) * (EMBED_SIZEOF(KneePeriod)),
                                platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        if (sort_scratch == EMBED_NULL)
        {
            platform_terminal_write(1, "the pool refused the cell of a sort\n", 36ULL);
            platform_process_ended(1);
        }
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = periods, .bytes = EMBED_SIZEOF(KneePeriod),
                         .scratch = sort_scratch, .count = (embed_word)*count, .order = knee_period_order);
        platform_cell_released(sort_scratch, platform_place_g_program_owner);
    }
    return periods;
}

// the residual's own check of a series' orders, on one voxel. The check encodes its key from the orders alone. It
// refuses here the orders that it refuses in the set: an odd background order, or orders wider than its limbs
static int knee_orders_valid(const FlattenOrders *orders, EngineError *error)
{
    unsigned short voxel = 0u;
    int offset_halves[ENGINE_AXES] = {0, 0, 0};
    EngineResidualRequest request;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &request, .bytes = EMBED_SIZEOF(request), .val = 0);
    request.volume = &voxel;
    request.depth = 1u;
    request.height = 1u;
    request.width = 1u;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = request.smooth_orders, .src = orders->smooth,
               .bytes = EMBED_SIZEOF(request.smooth_orders));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = request.background_orders, .src = orders->background,
               .bytes = EMBED_SIZEOF(request.background_orders));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = request.comb, .src = orders->comb, .bytes = EMBED_SIZEOF(request.comb));
    request.unit_sweep = ENGINE_RESIDUAL_BY_UNIT_SWEEP;
    request.offset_halves = offset_halves;
    request.error = error;
    const unsigned int *device_residual = EMBED_NULL;
    return engine_residual(&request, &device_residual) == 0L;
}

// the flatten: each series of a set lowered to its residual by its own orders, and cut into bodies by the max tree.
// Every body is one vector magnitude in <set>/flattened.iapx (flatten_set). The orders of a series are s = b = P on
// each axis, with P from the periods.tsv of the pass. P = 0 leaves that axis unsmoothed. The flatten reports a
// series whose orders the residual refuses, and leaves it out. The rest are one job.
//
//   `knee_period flatten --readings <periods.tsv> --set <dir> [--list <file>]`
static int knee_flatten(int argc, char **argv)
{
    const char *readings = EMBED_NULL;
    const char *set = EMBED_NULL;
    const char *list = EMBED_NULL;
    for (int at = 1; (at + 1) < argc; at += 2)
    {
        const char *const value = argv[at + 1];
        readings = (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = argv[at], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                               .other = "--readings", .ci = EMBED_FALSE))
                       ? value
                       : readings;
        set = (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = argv[at], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                          .other = "--set", .ci = EMBED_FALSE))
                  ? value
                  : set;
        list = (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = argv[at], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                           .other = "--list", .ci = EMBED_FALSE))
                   ? value
                   : list;
    }
    if ((readings == EMBED_NULL) || (set == EMBED_NULL))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "usage: knee_period flatten --readings "
                                             "<periods.tsv> --set <dir> [--list <file>]");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 2;
    }
    unsigned long long period_count = 0ULL;
    KneePeriod *const periods = knee_periods_read(readings, &period_count);
    if (periods == EMBED_NULL)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  ");
            mmgr_line_put(&engine_note.line, readings);
            mmgr_line_put(&engine_note.line, " did not read");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 1;
    }
    char **names = EMBED_NULL;
    unsigned int count = 0u;
    if (list != EMBED_NULL)
    {
        // The program reads its series names once and keeps them to its end: the persistent tier
        KneeLines listed;
        (void)knee_lines_read(list, PLATFORM_TIER_PERSISTENT, &listed);
        knee_named_lines(&listed);
        names = listed.lines;
        // a list names fewer series than an unsigned int counts
        count = (unsigned int)listed.count;
    }
    else
    {
        count = engine_set_samples(set, &names);
    }
    // The orders, the names and the lanes of each series last to the end of the flatten. The program ends when the
    // flatten returns: the persistent tier
    FlattenOrders *const orders = (FlattenOrders *)platform_cell_cleared(
        (embed_word)count + 1u, EMBED_SIZEOF(FlattenOrders), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    char **const flat_names = (char **)platform_cell_cleared((embed_word)count + 1u, EMBED_SIZEOF(char *),
                                                             platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    unsigned long long *const lanes =
        (unsigned long long *)platform_cell_cleared((embed_word)count + 1u, EMBED_SIZEOF(unsigned long long),
                                                    platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    if ((count == 0u) || (orders == EMBED_NULL) || (flat_names == EMBED_NULL) || (lanes == EMBED_NULL))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  ");
            mmgr_line_put(&engine_note.line, set);
            mmgr_line_put(&engine_note.line, ": no series, or no room to store them");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 1;
    }
    unsigned long long largest = 0ULL;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        KneePeriod key;
        const KneePeriod *const found =
            knee_name_copied(key.name, names[at])
                ? (const KneePeriod *)platform_sorted_found(&key, periods, (embed_word)period_count,
                                                            EMBED_SIZEOF(KneePeriod), knee_period_order)
                : EMBED_NULL;
        unsigned long long extent[4] = {0ULL, 0ULL, 0ULL, 0ULL};
        EngineError error;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
        if ((found == EMBED_NULL) || (engine_iapx_head(set, names[at], extent, &error) != 0L))
        {
            {
                EngineNote engine_note;
                engine_note_begun(&engine_note);
                mmgr_line_put(&engine_note.line, "  ");
                mmgr_line_put(&engine_note.line, names[at]);
                mmgr_line_put(&engine_note.line, ": ");
                mmgr_line_put(&engine_note.line,
                              (found == EMBED_NULL) ? "no reading names it" : "the head did not read");
                mmgr_line_ch(&engine_note.line, '\n');
                engine_note_written(&engine_note);
            }
            return 1;
        }
        for (unsigned int axis = 0u; axis < KNEE_RANK; axis += 1u)
        {
            orders[at].smooth[axis] = found->period[axis];
            orders[at].background[axis] = found->period[axis];
        }
        lanes[at] = extent[0] * extent[1] * extent[2] * extent[3];
        largest = (lanes[at] > largest) ? lanes[at] : largest;
    }
    // the bytes of the flatten over every series named. The check of the orders leaves some out, and never adds one
    EngineError counted;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &counted, .bytes = EMBED_SIZEOF(counted), .val = 0);
    FlattenSetRequest named;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &named, .bytes = EMBED_SIZEOF(named), .val = 0);
    named.set = set;
    named.names = names;
    named.count = count;
    named.orders = orders;
    named.error = &counted;
    const unsigned long long needed = flatten_set_bytes(&named);
    if ((needed == 0ULL) || !knee_pool_taken(needed))
    {
        return 1;
    }
    const unsigned long long shape[KNEE_RANK] = {largest, 0ULL, 0ULL};
    KneeJob job;
    if (!knee_job_submit("knee flatten", shape, needed, &job))
    {
        return 1;
    }
    // the run checks each distinct set of orders once, and every series that shares it takes its answer
    unsigned char *const fits = (unsigned char *)platform_cell_cleared(
        (embed_word)count + 1u, 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    EngineError *const refusals = (EngineError *)platform_cell_cleared(
        (embed_word)count + 1u, EMBED_SIZEOF(EngineError), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if ((fits == EMBED_NULL) || (refusals == EMBED_NULL))
    {
        knee_job_release("knee flatten", &job);
        return 1;
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        unsigned int earlier = 0u;
        while ((earlier < at) && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = &orders[earlier], .other = &orders[at],
                                             .bytes = EMBED_SIZEOF(FlattenOrders)) != 0))
        {
            earlier += 1u;
        }
        if (earlier < at)
        {
            fits[at] = fits[earlier];
            refusals[at] = refusals[earlier];
        }
        else
        {
            fits[at] = knee_orders_valid(&orders[at], &refusals[at]) ? 1u : 0u;
        }
    }
    unsigned int flattened_count = 0u;
    unsigned int left = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (fits[at] != 0u)
        {
            orders[flattened_count] = orders[at];
            flat_names[flattened_count] = names[at];
            flattened_count += 1u;
        }
        else
        {
            left += 1u;
            {
                VerbaLinea *const output_line = platform_line_out();
                mmgr_line_put(output_line, "  left out  ");
                mmgr_line_put(output_line, names[at]);
                mmgr_line_put(output_line, "  P ");
                mmgr_line_decimal(output_line, orders[at].smooth[0], 1u);
                mmgr_line_put(output_line, " ");
                mmgr_line_decimal(output_line, orders[at].smooth[1], 1u);
                mmgr_line_put(output_line, " ");
                mmgr_line_decimal(output_line, orders[at].smooth[2], 1u);
                mmgr_line_put(output_line, "  (type ");
                mmgr_line_decimal(output_line, refusals[at].type, 1u);
                mmgr_line_put(output_line, ", module ");
                mmgr_line_decimal(output_line, refusals[at].module, 1u);
                mmgr_line_put(output_line, ", site ");
                mmgr_line_decimal(output_line, refusals[at].site, 1u);
                mmgr_line_put(output_line, ")");
                mmgr_line_ch(output_line, '\n');
                platform_line_out_ended();
            }
        }
    }
    platform_cell_released(fits, platform_place_g_program_owner);
    platform_cell_released(refusals, platform_place_g_program_owner);
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    FlattenSetRequest flatten;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &flatten, .bytes = EMBED_SIZEOF(flatten), .val = 0);
    flatten.set = set;
    flatten.names = flat_names;
    flatten.count = flattened_count;
    flatten.orders = orders;
    flatten.error = &error;
    const unsigned long long started = knee_now_microseconds();
    const int flattened = (flattened_count != 0u) && (flatten_set(&flatten) != 0);
    const int released = knee_job_release("knee flatten", &job);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  the flatten is done: ");
        mmgr_line_decimal(output_line, count, 1u);
        mmgr_line_put(output_line, " series named, ");
        mmgr_line_decimal(output_line, flattened ? flattened_count : 0u, 1u);
        mmgr_line_put(output_line, " flattened, ");
        mmgr_line_decimal(output_line, left, 1u);
        mmgr_line_put(output_line, " left out, ");
        mmgr_line_decimal(output_line, knee_now_microseconds() - started, 1u);
        mmgr_line_put(output_line, " us");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    if (!flattened)
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "  the flatten did not finish (type ");
        mmgr_line_decimal(&engine_note.line, error.type, 1u);
        mmgr_line_put(&engine_note.line, ", module ");
        mmgr_line_decimal(&engine_note.line, error.module, 1u);
        mmgr_line_put(&engine_note.line, ", site ");
        mmgr_line_decimal(&engine_note.line, error.site, 1u);
        mmgr_line_put(&engine_note.line, ")");
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
    }
    return (flattened && released) ? 0 : 1;
}

// the elements that give the size of a voxel. Spacing Between Slices (0018,0088) contains z. Pixel Spacing (0028,0030)
// contains y then x, the spacing between rows and then between columns
#define KNEE_SPACING_ELEMENTS 2u

static const unsigned int KNEE_SPACING_GROUP[KNEE_SPACING_ELEMENTS] = {0x0018u, 0x0028u};

static const unsigned int KNEE_SPACING_TAG[KNEE_SPACING_ELEMENTS] = {0x0088u, 0x0030u};

static const unsigned int KNEE_SPACING_WANT[KNEE_SPACING_ELEMENTS] = {1u, 2u};

static const unsigned int KNEE_SPACING_AXIS[KNEE_SPACING_ELEMENTS] = {0u, 1u};

static void knee_exact_of(unsigned long long value, OriorExactInteger *out)
{
    orior_exact_zero(out);
    out->limb[0] = (embed_u32)(value & 0xFFFFFFFFULL);
    out->limb[1] = (embed_u32)(value >> 32u);
    out->sign = (value != 0ULL) ? 1 : 0;
}

// two decimals carried to the lesser exponent of the two, where their mantissas add, subtract and compare. Returns 0
// where the carry of the one at the larger exponent fails
static int knee_decimal_align(const DicomDecimal *one, const DicomDecimal *other, DicomDecimal *left,
                              DicomDecimal *right)
{
    *left = *one;
    *right = *other;
    DicomDecimal *const wide = (left->exponent > right->exponent) ? left : right;
    const long long low = (left->exponent < right->exponent) ? left->exponent : right->exponent;
    const long long gap = wide->exponent - low;
    // the gap is at max ORIOR_EXACT_DIGITS here, and fits an embed_u32 exactly
    if ((gap > (long long)ORIOR_EXACT_DIGITS) ||
        (orior_exact_scale_by_ten(&wide->mantissa, (embed_u32)gap) != ORIOR_EXACT_OK))
    {
        return 0;
    }
    wide->exponent = low;
    return 1;
}

// the order of two decimals by value, -1, 0 or 1, into `order`; returns 0 where they do not align
static int knee_decimal_order(const DicomDecimal *one, const DicomDecimal *other, int *order)
{
    DicomDecimal left;
    DicomDecimal right;
    if (!knee_decimal_align(one, other, &left, &right))
    {
        return 0;
    }
    *order = orior_exact_compare(&left.mantissa, &right.mantissa);
    return 1;
}

// one minus the other, exactly
static int knee_decimal_difference(const DicomDecimal *one, const DicomDecimal *other, DicomDecimal *out)
{
    DicomDecimal left;
    DicomDecimal right;
    if (!knee_decimal_align(one, other, &left, &right))
    {
        return 0;
    }
    out->exponent = left.exponent;
    return orior_exact_subtract(&left.mantissa, &right.mantissa, &out->mantissa) == ORIOR_EXACT_OK;
}

// one plus the other times itself, exactly: the sum of squares that gives a distance
static int knee_decimal_square_into(DicomDecimal *sum, const DicomDecimal *value)
{
    DicomDecimal square;
    square.exponent = 2LL * value->exponent;
    if (orior_exact_multiply(&value->mantissa, &value->mantissa, &square.mantissa) != ORIOR_EXACT_OK)
    {
        return 0;
    }
    if (sum->mantissa.sign == 0)
    {
        *sum = square;
        return 1;
    }
    DicomDecimal left;
    DicomDecimal right;
    if (!knee_decimal_align(sum, &square, &left, &right))
    {
        return 0;
    }
    sum->exponent = left.exponent;
    return orior_exact_add(&left.mantissa, &right.mantissa, &sum->mantissa) == ORIOR_EXACT_OK;
}

// a positive decimal as its mantissa's digits, e, and its exponent: 0.3125 is 3125e-4. The digits come nine at a time,
// the remainders of exact division by 10^9
static int knee_decimal_add(PlatformText *text, const DicomDecimal *value)
{
    if (value->mantissa.sign <= 0)
    {
        return 0;
    }
    OriorExactInteger rest = value->mantissa;
    OriorExactInteger billion;
    knee_exact_of(1000000000ULL, &billion);
    unsigned int groups[(ORIOR_EXACT_DIGITS / 9u) + 2u];
    unsigned int count = 0u;
    while ((rest.sign != 0) && (count < ((ORIOR_EXACT_DIGITS / 9u) + 2u)))
    {
        OriorExactInteger quotient;
        OriorExactInteger remainder;
        if (orior_exact_divide(&rest, &billion, &quotient, &remainder) != ORIOR_EXACT_OK)
        {
            return 0;
        }
        groups[count] = remainder.limb[0];
        count += 1u;
        rest = quotient;
    }
    if (rest.sign != 0)
    {
        return 0;
    }
    VerbaLinea *const line = &text->line;
    mmgr_line_ch(line, '\t');
    mmgr_line_decimal(line, groups[count - 1u], 1u);
    for (unsigned int group = count - 1u; group > 0u; group -= 1u)
    {
        mmgr_line_decimal(line, groups[group - 1u], 9u);
    }
    mmgr_line_ch(line, 'e');
    mmgr_line_decimal_signed(line, value->exponent);
    return mmgr_line_ok(line) != 0;
}

static int knee_text_order(const void *left, const void *right)
{
    return knee_names_ordered(*(const char *const *)left, *(const char *const *)right);
}

// A spacing line or a ladder line starts with its series. The call cuts each body line of `kept` at its first tab.
// It keeps the series that the run already wrote, in place, at the start of the lines. Where `ended` is 1, a ladder
// keeps only the series that have an end line. 1, or 0 where a line has no tab
static int knee_written_names(KneeLines *kept, int ended)
{
    embed_word names = 0u;
    for (embed_word at = 0u; at < kept->count; at += 1u)
    {
        char *const line = kept->lines[at];
        const char *const tab =
            EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '\t');
        if (tab == EMBED_NULL)
        {
            return 0;
        }
        const int end = EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = tab + 1, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                   .other = "end\t", .ci = EMBED_FALSE);
        if ((ended == 0) || (end != 0))
        {
            line[tab - line] = '\0';
            kept->lines[names] = line;
            names += 1u;
        }
    }
    kept->count = names;
    return 1;
}

// the spacing: each series' voxel in mm, exactly as its DICOM headers write it, read from the side bytes of every slice
// in its crystal. A stopped run resumes from its file. A line contains:
//   - the series.
//   - z, y and x, each the largest that any slice writes ("-" where no slice contains the element).
//   - the slices.
//   - for each element, the slices that do not write that largest value.
//   - z² from slice positions: the largest squared distance from one slice's position to the next ("-" where a slice
//     contains no position).
//   - the gaps whose square is not that largest.
//
//   `knee_period spacing --set <dir> --out <spacing.tsv>`
static int knee_spacing(int argc, char **argv)
{
    const char *set = EMBED_NULL;
    const char *out = EMBED_NULL;
    for (int at = 1; (at + 1) < argc; at += 2)
    {
        const char *const value = argv[at + 1];
        set = (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = argv[at], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                          .other = "--set", .ci = EMBED_FALSE))
                  ? value
                  : set;
        out = (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = argv[at], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                          .other = "--out", .ci = EMBED_FALSE))
                  ? value
                  : out;
    }
    if ((set == EMBED_NULL) || (out == EMBED_NULL))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "usage: knee_period spacing --set <dir> --out <spacing.tsv>");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 2;
    }
    PlatformText header;
    platform_text_begun(&header, KNEE_TEXT_BYTES, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    mmgr_line_put(&header.line,
                  "# series\tz\ty\tx\tslices\tapart (0018,0088)\tapart (0028,0030)\tz² from positions\tgaps apart\n");
    // The series already written last to the end of the program. No call holds that life: the persistent tier
    KneeLines written;
    int existed = 0;
    if (!mmgr_line_ok(&header.line) || !knee_resume(out, &header, PLATFORM_TIER_PERSISTENT, &written, &existed))
    {
        platform_text_ended(&header);
        return 1;
    }
    if (!knee_written_names(&written, 0))
    {
        knee_lines_released(&written);
        platform_text_ended(&header);
        return 1;
    }
    {
        // the sort of MMgr, a merge through a temporary cell of every element
        void *const sort_scratch =
            platform_cell_taken((unsigned long long)((embed_word)written.count) * (EMBED_SIZEOF(char *)),
                                platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        if (sort_scratch == EMBED_NULL)
        {
            platform_terminal_write(1, "the pool refused the cell of a sort\n", 36ULL);
            platform_process_ended(1);
        }
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = written.lines, .bytes = EMBED_SIZEOF(char *),
                         .scratch = sort_scratch, .count = (embed_word)written.count, .order = knee_text_order);
        platform_cell_released(sort_scratch, platform_place_g_program_owner);
    }
    PlatformFile *const file = platform_file_open(out, "ab");
    const int header_written = (file != EMBED_NULL) && (existed || knee_text_written(&header, file));
    platform_text_ended(&header);
    if (!header_written)
    {
        if (file != EMBED_NULL)
        {
            platform_file_close(file);
        }
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  ");
            mmgr_line_put(&engine_note.line, out);
            mmgr_line_put(&engine_note.line, " did not open for writing");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 1;
    }
    char **names = EMBED_NULL;
    const unsigned int count = engine_set_samples(set, &names);
    unsigned long long most = 0ULL;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        KneeSeries series;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &series, .bytes = EMBED_SIZEOF(series), .val = 0);
        series.set = set;
        series.name = names[at];
        EngineError error;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
        // the loop below reports a series whose head does not read
        const unsigned long long bytes =
            (engine_iapx_head(set, names[at], series.extent, &error) == 0L) ? knee_load_bytes(&series) : 0ULL;
        most = (bytes > most) ? bytes : most;
    }
    engine_error_clear();
    if (!knee_pool_taken(most))
    {
        platform_file_close(file);
        return 1;
    }
    unsigned int read = 0u;
    unsigned int failed = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if ((written.count != 0ULL) && (platform_sorted_found(&names[at], written.lines, (embed_word)written.count,
                                                              EMBED_SIZEOF(char *), knee_text_order) != EMBED_NULL))
        {
            continue;
        }
        KneeSeries series;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &series, .bytes = EMBED_SIZEOF(series), .val = 0);
        series.set = set;
        series.name = names[at];
        EngineError error;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
        EngineSignum root;
        EngineSideBytes side;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &side, .bytes = EMBED_SIZEOF(side), .val = 0);
        unsigned short *volume = EMBED_NULL;
        int good = (engine_iapx_head(set, names[at], series.extent, &error) == 0L) && (series.extent[0] == 1ULL) &&
                   ((volume = knee_load(&series, &root, &side)) != EMBED_NULL) && (side.leaves != 0ULL);
        platform_cell_released(volume, platform_place_g_program_owner);
        const embed_word leaves = good ? (embed_word)side.leaves : 0u;
        DicomDecimal *const read_values =
            (DicomDecimal *)platform_cell_cleared((leaves * KNEE_RANK) + 1u, EMBED_SIZEOF(DicomDecimal),
                                                  platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        unsigned int *const read_found = (unsigned int *)platform_cell_cleared(
            leaves + 1u, EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        good = good && (read_values != EMBED_NULL) && (read_found != EMBED_NULL);
        DicomDecimal largest[KNEE_RANK];
        EMBED_CALL(memor.set, MemoriaCfg, .dst = largest, .bytes = EMBED_SIZEOF(largest), .val = 0);
        unsigned int present[KNEE_RANK] = {0u, 0u, 0u};
        unsigned long long apart[KNEE_SPACING_ELEMENTS] = {0ULL, 0ULL};
        for (unsigned int element = 0u; good && (element < KNEE_SPACING_ELEMENTS); element += 1u)
        {
            const unsigned int axis = KNEE_SPACING_AXIS[element];
            const unsigned int want = KNEE_SPACING_WANT[element];
            for (embed_word leaf = 0u; good && (leaf < leaves); leaf += 1u)
            {
                DicomDecimal *const value = &read_values[leaf * KNEE_RANK];
                good = dicom_side_decimal_list(&side, leaf, KNEE_SPACING_GROUP[element], KNEE_SPACING_TAG[element],
                                               want, value, &read_found[leaf], &error) != 0;
                for (unsigned int place = 0u; good && (read_found[leaf] != 0u) && (place < want); place += 1u)
                {
                    int order = 1;
                    good = (present[axis + place] == 0u) ||
                           knee_decimal_order(&value[place], &largest[axis + place], &order);
                    largest[axis + place] = (good && (order > 0)) ? value[place] : largest[axis + place];
                    present[axis + place] = 1u;
                }
            }
            for (embed_word leaf = 0u; good && (leaf < leaves); leaf += 1u)
            {
                int same = (read_found[leaf] != 0u);
                for (unsigned int place = 0u; good && same && (place < want); place += 1u)
                {
                    int order = 0;
                    good = knee_decimal_order(&read_values[(leaf * KNEE_RANK) + place], &largest[axis + place], &order);
                    same = (order == 0);
                }
                apart[element] += (good && !same) ? 1ULL : 0ULL;
            }
        }
        // the squared distance between the position (0020,0032) of each slice and that of the next, in the sorted order
        // of the slices. Also the largest of them, and the gaps that differ from it
        DicomDecimal widest;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &widest, .bytes = EMBED_SIZEOF(widest), .val = 0);
        unsigned int positioned = (leaves >= 2u) ? 1u : 0u;
        for (embed_word leaf = 0u; good && positioned && (leaf < leaves); leaf += 1u)
        {
            good = dicom_side_decimal_list(&side, leaf, 0x0020u, 0x0032u, KNEE_RANK, &read_values[leaf * KNEE_RANK],
                                           &read_found[leaf], &error) != 0;
            positioned = good && (read_found[leaf] != 0u);
        }
        DicomDecimal *const gaps =
            (good && positioned)
                ? (DicomDecimal *)platform_cell_cleared(leaves, EMBED_SIZEOF(DicomDecimal),
                                                        platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
                : EMBED_NULL;
        positioned = positioned && (gaps != EMBED_NULL);
        for (embed_word leaf = 0u; good && positioned && ((leaf + 1u) < leaves); leaf += 1u)
        {
            for (unsigned int place = 0u; good && (place < KNEE_RANK); place += 1u)
            {
                DicomDecimal step;
                good = knee_decimal_difference(&read_values[((leaf + 1u) * KNEE_RANK) + place],
                                               &read_values[(leaf * KNEE_RANK) + place], &step) &&
                       knee_decimal_square_into(&gaps[leaf], &step);
            }
            int order = 1;
            good = good && ((leaf == 0u) || knee_decimal_order(&gaps[leaf], &widest, &order));
            widest = (good && (order > 0)) ? gaps[leaf] : widest;
        }
        unsigned long long gaps_apart = 0ULL;
        for (embed_word leaf = 0u; good && positioned && ((leaf + 1u) < leaves); leaf += 1u)
        {
            int order = 0;
            good = knee_decimal_order(&gaps[leaf], &widest, &order);
            gaps_apart += (good && (order != 0)) ? 1ULL : 0ULL;
        }
        positioned = positioned && (widest.mantissa.sign > 0);
        const unsigned long long leaves_read = side.leaves;
        platform_cell_released(read_values, platform_place_g_program_owner);
        platform_cell_released(read_found, platform_place_g_program_owner);
        platform_cell_released(gaps, platform_place_g_program_owner);
        engine_side_release(&side);
        // The line of the series goes after the cells of its read, which are back
        PlatformText line;
        platform_text_begun(&line, KNEE_TEXT_BYTES, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        mmgr_line_put(&line.line, names[at]);
        for (unsigned int axis = 0u; good && (axis < KNEE_RANK); axis += 1u)
        {
            if (present[axis] != 0u)
            {
                good = knee_decimal_add(&line, &largest[axis]);
            }
            else
            {
                mmgr_line_put(&line.line, "\t-");
            }
        }
        mmgr_line_ch(&line.line, '\t');
        mmgr_line_decimal(&line.line, leaves_read, 1u);
        mmgr_line_ch(&line.line, '\t');
        mmgr_line_decimal(&line.line, apart[0], 1u);
        mmgr_line_ch(&line.line, '\t');
        mmgr_line_decimal(&line.line, apart[1], 1u);
        if (positioned)
        {
            good = good && knee_decimal_add(&line, &widest);
        }
        else
        {
            mmgr_line_put(&line.line, "\t-");
        }
        mmgr_line_ch(&line.line, '\t');
        mmgr_line_decimal(&line.line, gaps_apart, 1u);
        mmgr_line_ch(&line.line, '\n');
        good = good && knee_text_written(&line, file);
        if (good)
        {
            platform_file_flush(file);
            read += 1u;
            {
                VerbaLinea *const output_line = platform_line_out();
                mmgr_line_put(output_line, "  spacing ");
                mmgr_line_decimal(output_line, at + 1u, 1u);
                mmgr_line_put(output_line, "/");
                mmgr_line_decimal(output_line, count, 1u);
                mmgr_line_put(output_line, "  ");
                mmgr_line_put(output_line, platform_text_bytes(&line));
                platform_line_out_ended();
            }
        }
        else
        {
            failed += 1u;
            {
                EngineNote engine_note;
                engine_note_begun(&engine_note);
                mmgr_line_put(&engine_note.line, "  ");
                mmgr_line_put(&engine_note.line, names[at]);
                mmgr_line_put(&engine_note.line, ": the spacing did not read (type ");
                mmgr_line_decimal(&engine_note.line, error.type, 1u);
                mmgr_line_put(&engine_note.line, ", module ");
                mmgr_line_decimal(&engine_note.line, error.module, 1u);
                mmgr_line_put(&engine_note.line, ", site ");
                mmgr_line_decimal(&engine_note.line, error.site, 1u);
                mmgr_line_put(&engine_note.line, ")");
                mmgr_line_ch(&engine_note.line, '\n');
                engine_note_written(&engine_note);
            }
        }
        platform_text_ended(&line);
    }
    platform_file_close(file);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  the spacing is done: ");
        mmgr_line_decimal(output_line, count, 1u);
        mmgr_line_put(output_line, " series, ");
        mmgr_line_decimal(output_line, read, 1u);
        mmgr_line_put(output_line, " read, ");
        mmgr_line_decimal(output_line, failed, 1u);
        mmgr_line_put(output_line, " did not read");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return (failed == 0u) ? 0 : 1;
}

// each series' voxel from a spacing.tsv, as the square of z, y and x. The z² comes from Spacing Between Slices where a
// slice writes it, and from the positions of the slices where none does. `present` is 0 where neither is in the line
typedef struct
{
    char name[KNEE_NAME_BYTES];
    unsigned int present[KNEE_RANK];
    DicomDecimal square[KNEE_RANK];
} KneeSpacing;

static int knee_spacing_order(const void *left, const void *right)
{
    return knee_names_ordered(((const KneeSpacing *)left)->name, ((const KneeSpacing *)right)->name);
}

// a field as knee_spacing writes it, the mantissa's digits, e, then the exponent, into `value`; `present` 0 for "-"
static int knee_spacing_field(const char *field, DicomDecimal *value, unsigned int *present)
{
    *present = 0u;
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = field, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "-",
                   .ci = EMBED_FALSE))
    {
        return 1;
    }
    const char *const mark =
        EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = field, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = 'e');
    if ((mark == EMBED_NULL) || (mark == field))
    {
        return 0;
    }
    char *end = EMBED_NULL;
    const long long exponent =
        (long long)EMBED_CALL(cellul.to_long, TransfiguroCfg, .src = mark + 1, .end = (const char **)(&end));
    if ((end == (mark + 1)) || (*end != '\0') ||
        (orior_exact_from_decimal(field, (embed_word)(mark - field), 0u, &value->mantissa) != ORIOR_EXACT_OK) ||
        (value->mantissa.sign <= 0))
    {
        return 0;
    }
    value->exponent = exponent;
    *present = 1u;
    return 1;
}

static KneeSpacing *knee_spacings_read(const char *path, unsigned long long *count)
{
    *count = 0ULL;
    // The lines go back before this call returns: the temporary tier
    KneeLines read;
    int ok = knee_lines_read(path, PLATFORM_TIER_TEMPORARY, &read);
    const embed_word room = knee_record_lines(&read);
    // The spacings last past this call until the caller gives them back. No call below the caller holds that life:
    // the persistent tier
    KneeSpacing *const spacings =
        ok ? (KneeSpacing *)platform_cell_cleared((unsigned long long)room + 1ULL, EMBED_SIZEOF(KneeSpacing),
                                                  platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT)
           : EMBED_NULL;
    ok = ok && (spacings != EMBED_NULL);
    for (embed_word line_at = 0u; ok && (line_at < room); line_at += 1u)
    {
        char *const line = read.lines[line_at];
        KneeSpacing *const spacing = &spacings[*count];
        // the fields read: the name, z, y and x at 1 to 3, and z² from the positions at 7
        DicomDecimal value[KNEE_RANK];
        DicomDecimal positions;
        unsigned int value_present[KNEE_RANK] = {0u, 0u, 0u};
        unsigned int positions_present = 0u;
        char *field = line;
        unsigned int at = 0u;
        while (ok && (field != EMBED_NULL))
        {
            // the tab of the field, reached through the field itself, which the loop writes
            const char *const found =
                EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = field, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '\t');
            char *const tab = (found != EMBED_NULL) ? &field[found - field] : EMBED_NULL;
            if (tab != EMBED_NULL)
            {
                *tab = '\0';
            }
            ok = ((at == 0u) || (at > 7u) || ((at > 3u) && (at < 7u))) ||
                 ((at <= 3u) ? knee_spacing_field(field, &value[at - 1u], &value_present[at - 1u])
                             : knee_spacing_field(field, &positions, &positions_present));
            field = (tab != EMBED_NULL) ? (tab + 1) : EMBED_NULL;
            at += 1u;
        }
        ok = ok && (at >= 8u);
        for (unsigned int axis = 0u; ok && (axis < KNEE_RANK); axis += 1u)
        {
            if (value_present[axis] != 0u)
            {
                ok = knee_decimal_square_into(&spacing->square[axis], &value[axis]);
                spacing->present[axis] = 1u;
            }
            else if ((axis == 0u) && (positions_present != 0u))
            {
                spacing->square[axis] = positions;
                spacing->present[axis] = 1u;
            }
        }
        if (!ok)
        {
            {
                EngineNote engine_note;
                engine_note_begun(&engine_note);
                mmgr_line_put(&engine_note.line, "  ");
                mmgr_line_put(&engine_note.line, path);
                mmgr_line_put(&engine_note.line,
                              ": a spacing line does not contain a name, z, y, x and z² from the positions");
                mmgr_line_ch(&engine_note.line, '\n');
                engine_note_written(&engine_note);
            }
        }
        ok = ok && knee_name_copied(spacing->name, line);
        *count += ok ? 1ULL : 0ULL;
    }
    knee_lines_released(&read);
    if (!ok)
    {
        platform_cell_released(spacings, platform_place_g_program_owner);
        *count = 0ULL;
        return EMBED_NULL;
    }
    {
        // the sort of MMgr, a merge through a temporary cell of every element
        void *const sort_scratch =
            platform_cell_taken((unsigned long long)((embed_word)*count) * (EMBED_SIZEOF(KneeSpacing)),
                                platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        if (sort_scratch == EMBED_NULL)
        {
            platform_terminal_write(1, "the pool refused the cell of a sort\n", 36ULL);
            platform_process_ended(1);
        }
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = spacings, .bytes = EMBED_SIZEOF(KneeSpacing),
                         .scratch = sort_scratch, .count = (embed_word)*count, .order = knee_spacing_order);
        platform_cell_released(sort_scratch, platform_place_g_program_owner);
    }
    return spacings;
}

// a rung's orders: on each axis its order n_a, positioned as spaced pairs, the smooth's from 0 to n_a and the
// background's from n_a to 2 n_a. And the comb P
typedef struct
{
    unsigned int order[KNEE_RANK];
    unsigned int comb[KNEE_RANK];
    unsigned int smooth_spaced[KNEE_RANK][ENGINE_SPACINGS];
    unsigned int background_spaced[KNEE_RANK][ENGINE_SPACINGS];
} KneeOrders;

// spaced pairs from the order `from` to the order `to`, both even. A pair at spacing s adds the order 2 s², the
// variance of a binomial of that order. Each pair takes the widest s, a power of two, that meets two limits. Its 2 s²
// is at max the order already reached (2 at the start), and at max what remains. The gaps between its taps fall inside
// the smooth before it. The pairs from 0 to n are the start of the pairs from 0 to 2 n
static void knee_spaced_pairs(unsigned long long from, unsigned long long to, unsigned int pairs[ENGINE_SPACINGS])
{
    unsigned long long reached = from;
    while (reached < to)
    {
        const unsigned long long room = (reached > 2ULL) ? reached : 2ULL;
        const unsigned long long left = to - reached;
        unsigned int spacing = 0u;
        while (((spacing + 1u) < ENGINE_SPACINGS) && ((2ULL << (2u * (spacing + 1u))) <= room) &&
               ((2ULL << (2u * (spacing + 1u))) <= left))
        {
            spacing += 1u;
        }
        pairs[spacing] += 1u;
        reached += 2ULL << (2u * spacing);
    }
}

// the residual request a rung's orders make: no unit orders, the spaced pairs and the comb
static void knee_residual_orders(const KneeOrders *orders, EngineResidualRequest *request)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = request->smooth_orders, .bytes = EMBED_SIZEOF(request->smooth_orders),
               .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = request->background_orders,
               .bytes = EMBED_SIZEOF(request->background_orders), .val = 0);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = request->comb, .src = orders->comb, .bytes = EMBED_SIZEOF(request->comb));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = request->smooth_spaced, .src = orders->smooth_spaced,
               .bytes = EMBED_SIZEOF(request->smooth_spaced));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = request->background_spaced, .src = orders->background_spaced,
               .bytes = EMBED_SIZEOF(request->background_spaced));
}

// a rung's residual request over `extent`, in the fewest limbs that represent it; 0 where it needs more than the engine
// supports
static unsigned int knee_rung_request(const KneeOrders *orders, const unsigned int extent[KNEE_RANK],
                                      EngineResidualRequest *request)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = request, .bytes = EMBED_SIZEOF(*request), .val = 0);
    request->depth = extent[0];
    request->height = extent[1];
    request->width = extent[2];
    knee_residual_orders(orders, request);
    request->unit_sweep = ENGINE_RESIDUAL_BY_UNIT_SWEEP;
    const unsigned long long limbs = engine_residual_limbs(request);
    // the limbs stay at or below ENGINE_RESIDUAL_LIMBS here, and narrow exactly
    request->limbs = (limbs <= ENGINE_RESIDUAL_LIMBS) ? (unsigned int)limbs : 0u;
    return request->limbs;
}

// knee_rung_valid for a rung's orders
static int knee_rung_valid(const KneeOrders *orders, EngineError *error)
{
    unsigned short voxel = 0u;
    int offset_halves[ENGINE_AXES] = {0, 0, 0};
    const unsigned int one[KNEE_RANK] = {1u, 1u, 1u};
    EngineResidualRequest request;
    if (knee_rung_request(orders, one, &request) == 0u)
    {
        return 0;
    }
    request.volume = &voxel;
    request.offset_halves = offset_halves;
    request.error = error;
    const unsigned int *device_residual = EMBED_NULL;
    return engine_residual(&request, &device_residual) == 0L;
}

// a rung's orders. The axis of the finest voxel takes n. Every other axis takes the largest even n_a with n_a · d_a² ≤
// n · d², where d is the finest spacing. No axis smooths wider in mm than the finest does. Returns 0 where the spacing
// of an axis has no bound or does not carry exactly
static int knee_rung_orders(const KneeSpacing *spacing, unsigned int n, const unsigned int comb[KNEE_RANK],
                            KneeOrders *orders)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = orders, .bytes = EMBED_SIZEOF(*orders), .val = 0);
    for (unsigned int axis = 0u; axis < KNEE_RANK; axis += 1u)
    {
        if ((spacing->present[axis] == 0u) || (spacing->square[axis].mantissa.sign <= 0))
        {
            return 0;
        }
    }
    unsigned int finest = 0u;
    for (unsigned int axis = 1u; axis < KNEE_RANK; axis += 1u)
    {
        int order = 0;
        if (!knee_decimal_order(&spacing->square[axis], &spacing->square[finest], &order))
        {
            return 0;
        }
        finest = (order < 0) ? axis : finest;
    }
    OriorExactInteger width;
    knee_exact_of(n, &width);
    for (unsigned int axis = 0u; axis < KNEE_RANK; axis += 1u)
    {
        DicomDecimal finest_square;
        DicomDecimal axis_square;
        OriorExactInteger numerator;
        OriorExactInteger quotient;
        OriorExactInteger remainder;
        if (!knee_decimal_align(&spacing->square[finest], &spacing->square[axis], &finest_square, &axis_square) ||
            (orior_exact_multiply(&finest_square.mantissa, &width, &numerator) != ORIOR_EXACT_OK) ||
            (orior_exact_divide(&numerator, &axis_square.mantissa, &quotient, &remainder) != ORIOR_EXACT_OK))
        {
            return 0;
        }
        // the quotient is at max n, which fits one limb
        for (unsigned int limb = 1u; limb < ORIOR_EXACT_LIMBS; limb += 1u)
        {
            if (quotient.limb[limb] != 0u)
            {
                return 0;
            }
        }
        const unsigned int order = (unsigned int)quotient.limb[0] & ~1u;
        orders->order[axis] = order;
        orders->comb[axis] = comb[axis];
        knee_spaced_pairs(0ULL, order, orders->smooth_spaced[axis]);
        knee_spaced_pairs(order, 2ULL * order, orders->background_spaced[axis]);
    }
    return 1;
}

// the low 64 bits of the field of `bits` at `offset` in a packed magnitude
static unsigned long long knee_field_low(const unsigned int *magnitude, unsigned int offset, unsigned int bits)
{
    unsigned long long value = 0ULL;
    for (unsigned int bit = 0u; (bit < bits) && (bit < 64u); bit += 1u)
    {
        const unsigned int at = offset + bit;
        value |= (unsigned long long)((magnitude[at / 32u] >> (at % 32u)) & 1u) << bit;
    }
    return value;
}

// the steps that make 2^power: a constant below 2^32, times 2^32 as many times as 32 goes into power. Returns the step
// that stores it, and moves `at` past the steps it wrote
static unsigned int knee_power_steps(EngineRecordStep *steps, unsigned int *at, unsigned int power)
{
    const unsigned int made = *at;
    steps[made] = {ENGINE_RECORD_CONSTANT, 1u << (power % 32u), 0u, 0u};
    *at += 1u;
    unsigned int step = made;
    if (power >= 32u)
    {
        const unsigned int word = *at;
        steps[word] = {ENGINE_RECORD_CONSTANT, 0u, 1u, 0u};
        *at += 1u;
        for (unsigned int times = 0u; times < (power / 32u); times += 1u)
        {
            steps[*at] = {ENGINE_RECORD_PRODUCT, step, word, 0u};
            step = *at;
            *at += 1u;
        }
    }
    return step;
}

#define KNEE_LADDER_OWN 0u
#define KNEE_LADDER_BEFORE 1u
#define KNEE_LADDER_AFTER 2u
#define KNEE_LADDER_MEMBERS 3u

#define KNEE_LADDER_ROSE 0u
#define KNEE_LADDER_PEAKED 1u
#define KNEE_LADDER_OUTPUTS 2u

// the verdicts over a lane of three bodies: its own, its partner on the rung before, and its partner on the rung after.
// The verdicts read each body by its level, the residual at its peak voxel.
//
// A rung's residual has the gain 2^G, where G is the bits of its background term (knee_rung_gain). A level over 2^G is
// the response normalized. `rise` is G here less G before, and `fall` is G after less G here. The levels then compare
// exactly with no division. A partner that a lane does not have is a body of level 0.
//   - rose: the response here is above the one before, `c (c + 1)` with `c = COMPARE(level, before · 2^rise)`.
//   - peaked: rose, and the response here is not below the one after, `rose · (COMPARE(level · 2^fall, after) + 1)`.
static EngineRecordStep *knee_ladder_program(unsigned int rise, unsigned int fall, unsigned int *count,
                                             unsigned int outputs[KNEE_LADDER_OUTPUTS])
{
    // The steps last past this call until the caller gives them back. No call below the caller holds that life: the
    // persistent tier
    EngineRecordStep *const steps = (EngineRecordStep *)platform_cell_cleared(
        24u + (2u * ((rise / 32u) + (fall / 32u))), EMBED_SIZEOF(EngineRecordStep), platform_place_g_program_owner,
        PLATFORM_TIER_PERSISTENT);
    if (steps == EMBED_NULL)
    {
        return EMBED_NULL;
    }
    steps[0] = {ENGINE_RECORD_FIELD, MAX_TREE_FIELD_LEVEL, 0u, KNEE_LADDER_OWN};
    steps[1] = {ENGINE_RECORD_FIELD, MAX_TREE_FIELD_LEVEL, 0u, KNEE_LADDER_BEFORE};
    steps[2] = {ENGINE_RECORD_FIELD, MAX_TREE_FIELD_LEVEL, 0u, KNEE_LADDER_AFTER};
    steps[3] = {ENGINE_RECORD_CONSTANT, 1u, 0u, 0u};
    unsigned int at = 4u;
    const unsigned int rise_power = knee_power_steps(steps, &at, rise);
    const unsigned int fall_power = knee_power_steps(steps, &at, fall);
    const unsigned int before = at;
    steps[at++] = {ENGINE_RECORD_PRODUCT, 1u, rise_power, 0u};
    const unsigned int own = at;
    steps[at++] = {ENGINE_RECORD_PRODUCT, 0u, fall_power, 0u};
    const unsigned int rise_order = at;
    steps[at++] = {ENGINE_RECORD_COMPARE, 0u, before, 0u};
    const unsigned int rise_up = at;
    steps[at++] = {ENGINE_RECORD_SUM, rise_order, 3u, 0u};
    const unsigned int rose = at;
    steps[at++] = {ENGINE_RECORD_PRODUCT, rise_order, rise_up, 0u};
    const unsigned int fall_order = at;
    steps[at++] = {ENGINE_RECORD_COMPARE, own, 2u, 0u};
    const unsigned int start = at;
    steps[at++] = {ENGINE_RECORD_SUM, fall_order, 3u, 0u};
    const unsigned int peaked = at;
    steps[at++] = {ENGINE_RECORD_PRODUCT, rose, start, 0u};
    outputs[KNEE_LADDER_ROSE] = rose;
    outputs[KNEE_LADDER_PEAKED] = peaked;
    *count = at;
    return steps;
}

// one rung of a series. It holds:
//   - its orders.
//   - the packed magnitudes of its bodies, with a body of level 0 after them.
//   - their peak voxels in ascending order.
//   - the partner of each body on the rung before (`count` of that rung where it has none), and on the rung after.
//   - the labels and positive words of the voxels, which the next rung links against.
typedef struct
{
    KneeOrders orders;
    unsigned long long gain;
    unsigned int count;
    unsigned int *magnitudes;
    unsigned int *peaks;
    unsigned int *before;
    unsigned int *after;
    unsigned int *labels;
    unsigned long long *positive;
} KneeRung;

static void knee_rung_release(KneeRung *rung)
{
    platform_cell_released(rung->magnitudes, platform_place_g_program_owner);
    platform_cell_released(rung->peaks, platform_place_g_program_owner);
    platform_cell_released(rung->before, platform_place_g_program_owner);
    platform_cell_released(rung->after, platform_place_g_program_owner);
    platform_cell_released(rung->labels, platform_place_g_program_owner);
    platform_cell_released(rung->positive, platform_place_g_program_owner);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = rung, .bytes = EMBED_SIZEOF(*rung), .val = 0);
}

static int knee_peak_order(const void *left, const void *right)
{
    const unsigned int one = *(const unsigned int *)left;
    const unsigned int other = *(const unsigned int *)right;
    return (one < other) ? -1 : ((one > other) ? 1 : 0);
}

// the body of `peak` on a rung, or the rung's count where no body has it
static unsigned int knee_body_of(const KneeRung *rung, unsigned int peak)
{
    const unsigned int *const found = (const unsigned int *)platform_sorted_found(
        &peak, rung->peaks, (embed_word)rung->count, EMBED_SIZEOF(unsigned int), knee_peak_order);
    return (found != EMBED_NULL) ? (unsigned int)(found - rung->peaks) : rung->count;
}

// a rung cut into bodies: the residual on the device, the max tree's bodies and labels, and the packed bodies on the
// host. Returns 1 when the cut succeeds. Returns -1 where the residual refuses the request before it
// runs (a line of the extent too long for the unit sweep at these orders). Returns 0 on any other failure
static int knee_rung_cut(const unsigned short *volume, const unsigned int extent[KNEE_RANK],
                         const MaxTreeLayout *layout, unsigned int frame, KneeRung *rung, EngineError *error)
{
    const embed_word voxels = (embed_word)extent[0] * extent[1] * extent[2];
    const embed_word words = (voxels + 63u) / 64u;
    // The rung's cells last past this call until knee_rung_release. No call below the caller holds that life: the
    // persistent tier
    rung->labels = (unsigned int *)platform_cell_taken(voxels * EMBED_SIZEOF(unsigned int),
                                                       platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    rung->positive = (unsigned long long *)platform_cell_taken(
        words * EMBED_SIZEOF(unsigned long long), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    int offset_halves[ENGINE_AXES] = {0, 0, 0};
    EngineResidualRequest residual;
    if (knee_rung_request(&rung->orders, extent, &residual) == 0u)
    {
        return -1;
    }
    residual.volume = volume;
    residual.offset_halves = offset_halves;
    residual.error = error;
    const unsigned int *device_residual = EMBED_NULL;
    if ((rung->labels == EMBED_NULL) || (rung->positive == EMBED_NULL))
    {
        return 0;
    }
    if (engine_residual(&residual, &device_residual) != 0L)
    {
        return (error->type == ENGINE_ERROR_REQUEST) ? -1 : 0;
    }
    int ok = 1;
    unsigned int proof_count = 0u;
    unsigned int differ = 0u;
    MaxTreeObjectsRequest objects;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &objects, .bytes = EMBED_SIZEOF(objects), .val = 0);
    objects.device_residual = device_residual;
    objects.limbs = residual.limbs;
    objects.depth = extent[0];
    objects.height = extent[1];
    objects.width = extent[2];
    objects.labels = rung->labels;
    objects.positive_words = rung->positive;
    objects.proof_count = &proof_count;
    objects.faces_differ = &differ;
    objects.error = error;
    const long found = max_tree_objects(&objects);
    if (ok && ((found < 0L) || (proof_count != 1u)))
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "  rung ");
        mmgr_line_decimal(&engine_note.line, frame, 1u);
        mmgr_line_put(&engine_note.line, ": the max tree found ");
        mmgr_line_decimal_signed(&engine_note.line, found);
        mmgr_line_put(&engine_note.line, " bodies, ");
        mmgr_line_decimal(&engine_note.line, proof_count, 1u);
        mmgr_line_put(&engine_note.line, " proofs");
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
    }
    ok = (found >= 0L) && (proof_count == 1u);
    rung->count = ok ? (unsigned int)found : 0u;
    unsigned int *device_magnitudes = EMBED_NULL;
    const embed_word limbs = (embed_word)layout->limbs;
    // the rung keeps its bodies past this call, until its release: the persistent tier
    rung->magnitudes =
        ok ? (unsigned int *)platform_cell_cleared(((embed_word)rung->count + 1u) * limbs, EMBED_SIZEOF(unsigned int),
                                                   platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT)
           : EMBED_NULL;
    rung->peaks = ok ? (unsigned int *)platform_cell_taken(((embed_word)rung->count + 1u) * EMBED_SIZEOF(unsigned int),
                                                           platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT)
                     : EMBED_NULL;
    rung->before = ok ? (unsigned int *)platform_cell_taken(((embed_word)rung->count + 1u) * EMBED_SIZEOF(unsigned int),
                                                            platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT)
                      : EMBED_NULL;
    rung->after = ok ? (unsigned int *)platform_cell_taken(((embed_word)rung->count + 1u) * EMBED_SIZEOF(unsigned int),
                                                           platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT)
                     : EMBED_NULL;
    ok = ok && (rung->magnitudes != EMBED_NULL) && (rung->peaks != EMBED_NULL) && (rung->before != EMBED_NULL) &&
         (rung->after != EMBED_NULL) &&
         (platform_device_room_taken(((embed_word)rung->count + 1u) * limbs * EMBED_SIZEOF(unsigned int),
                                     platform_place_g_program_owner, 1, (void **)&device_magnitudes));
    unsigned long long lost = 0ULL;
    MaxTreePackRequest pack;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &pack, .bytes = EMBED_SIZEOF(pack), .val = 0);
    pack.layout = layout;
    pack.frame = frame;
    pack.device_magnitudes = device_magnitudes;
    pack.mismatches = &lost;
    pack.error = error;
    ok = ok && (max_tree_pack(&pack) == found) && (lost == 0ULL) &&
         ((rung->count == 0u) ||
          (platform_device_crossed_out(rung->magnitudes, device_magnitudes,
                                       (embed_word)rung->count * limbs * EMBED_SIZEOF(unsigned int))));
    platform_device_given(device_magnitudes, platform_place_g_program_owner);
    if ((found >= 0L) && !ok)
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "  rung ");
        mmgr_line_decimal(&engine_note.line, frame, 1u);
        mmgr_line_put(&engine_note.line, ": ");
        mmgr_line_decimal(&engine_note.line, rung->count, 1u);
        mmgr_line_put(&engine_note.line, " bodies did not pack (");
        mmgr_line_decimal(&engine_note.line, lost, 1u);
        mmgr_line_put(&engine_note.line, " bits lost)");
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
    }
    for (unsigned int body = 0u; ok && (body < rung->count); body += 1u)
    {
        const unsigned int *const magnitude = &rung->magnitudes[(embed_word)body * limbs];
        rung->peaks[body] = (unsigned int)knee_field_low(magnitude, layout->offset[MAX_TREE_FIELD_PEAK],
                                                         layout->bits[MAX_TREE_FIELD_PEAK]);
        // the code packs the bodies in the order of their peak voxels, and a bisection finds a peak
        ok = (body == 0u) || (rung->peaks[body] > rung->peaks[body - 1u]);
        if (!ok)
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  rung ");
            mmgr_line_decimal(&engine_note.line, frame, 1u);
            mmgr_line_put(&engine_note.line, ": body ");
            mmgr_line_decimal(&engine_note.line, body, 1u);
            mmgr_line_put(&engine_note.line, "'s peak ");
            mmgr_line_decimal(&engine_note.line, rung->peaks[body], 1u);
            mmgr_line_put(&engine_note.line, " is not past body ");
            mmgr_line_decimal(&engine_note.line, body - 1u, 1u);
            mmgr_line_put(&engine_note.line, "'s ");
            mmgr_line_decimal(&engine_note.line, rung->peaks[body - 1u], 1u);
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        rung->before[body] = 0u;
        rung->after[body] = 0u;
    }
    return ok;
}

// each body's partner on the rung after it. For every pair of bodies, body_overlap counts the voxels that both bodies
// contain. The heaviest matching of those counts gives the partners. `runs` takes the max runs that the overlap
// contained
static int knee_rung_link(KneeRung *earlier, KneeRung *later, const unsigned int extent[KNEE_RANK],
                          unsigned long long *runs)
{
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    for (unsigned int body = 0u; body < earlier->count; body += 1u)
    {
        earlier->after[body] = later->count;
    }
    for (unsigned int body = 0u; body < later->count; body += 1u)
    {
        later->before[body] = earlier->count;
    }
    if ((earlier->count == 0u) || (later->count == 0u))
    {
        return 1;
    }
    unsigned int capacity = earlier->count + later->count;
    unsigned int *peaks_before = EMBED_NULL;
    unsigned int *peaks_after = EMBED_NULL;
    unsigned int *counts = EMBED_NULL;
    long total = -1L;
    for (;;)
    {
        platform_cell_released(peaks_before, platform_place_g_program_owner);
        platform_cell_released(peaks_after, platform_place_g_program_owner);
        platform_cell_released(counts, platform_place_g_program_owner);
        peaks_before = (unsigned int *)platform_cell_taken((embed_word)capacity * EMBED_SIZEOF(unsigned int),
                                                           platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        peaks_after = (unsigned int *)platform_cell_taken((embed_word)capacity * EMBED_SIZEOF(unsigned int),
                                                          platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        counts = (unsigned int *)platform_cell_taken((embed_word)capacity * EMBED_SIZEOF(unsigned int),
                                                     platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        if ((peaks_before == EMBED_NULL) || (peaks_after == EMBED_NULL) || (counts == EMBED_NULL))
        {
            total = -1L;
            break;
        }
        BodyOverlapRequest overlap;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &overlap, .bytes = EMBED_SIZEOF(overlap), .val = 0);
        overlap.labels_before = earlier->labels;
        overlap.positive_before = earlier->positive;
        overlap.labels_after = later->labels;
        overlap.positive_after = later->positive;
        overlap.axes = KNEE_RANK;
        for (unsigned int axis = 0u; axis < KNEE_RANK; axis += 1u)
        {
            overlap.extents[axis] = extent[axis];
        }
        overlap.voxels = extent[0] * extent[1] * extent[2];
        overlap.capacity = capacity;
        overlap.peaks_before = peaks_before;
        overlap.peaks_after = peaks_after;
        overlap.counts = counts;
        overlap.error = &error;
        unsigned long long counted = 0ULL;
        overlap.runs = &counted;
        total = body_overlap_run(&overlap);
        *runs = (counted > *runs) ? counted : *runs;
        if ((total < 0L) || ((unsigned long)total <= (unsigned long)capacity))
        {
            break;
        }
        capacity = (unsigned int)total;
    }
    const unsigned int pairs = (total > 0L) ? (unsigned int)total : 0u;
    unsigned int *const before = (unsigned int *)platform_cell_taken(
        ((embed_word)pairs + 1u) * EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const after = (unsigned int *)platform_cell_taken(
        ((embed_word)pairs + 1u) * EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const weights = (unsigned int *)platform_cell_taken(
        ((embed_word)pairs + 1u) * EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned char *const chosen = (unsigned char *)platform_cell_cleared(
        (embed_word)pairs + 1u, 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    int ok = (total >= 0L) && (before != EMBED_NULL) && (after != EMBED_NULL) && (weights != EMBED_NULL) &&
             (chosen != EMBED_NULL);
    unsigned int linked = 0u;
    for (unsigned int pair = 0u; ok && (pair < pairs); pair += 1u)
    {
        const unsigned int one = knee_body_of(earlier, peaks_before[pair]);
        const unsigned int other = knee_body_of(later, peaks_after[pair]);
        if ((one == earlier->count) || (other == later->count))
        {
            continue;
        }
        before[linked] = one;
        after[linked] = other;
        weights[linked] = counts[pair];
        linked += 1u;
    }
    HeaviestMatchingRequest matching;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &matching, .bytes = EMBED_SIZEOF(matching), .val = 0);
    matching.before = before;
    matching.after = after;
    matching.counts = weights;
    matching.pairs = linked;
    matching.before_count = earlier->count;
    matching.after_count = later->count;
    matching.chosen = chosen;
    matching.error = &error;
    if (!ok)
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "  the overlap of ");
        mmgr_line_decimal(&engine_note.line, earlier->count, 1u);
        mmgr_line_put(&engine_note.line, " and ");
        mmgr_line_decimal(&engine_note.line, later->count, 1u);
        mmgr_line_put(&engine_note.line, " bodies did not run (");
        mmgr_line_decimal_signed(&engine_note.line, total);
        mmgr_line_put(&engine_note.line, " pairs)");
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
    }
    ok = ok && (heaviest_matching_run(&matching) != HEAVIEST_MATCHING_ERROR);
    if (error.type != ENGINE_ERROR_NONE)
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "  the link of two rungs: error type ");
        mmgr_line_decimal(&engine_note.line, error.type, 1u);
        mmgr_line_put(&engine_note.line, " of module ");
        mmgr_line_decimal(&engine_note.line, error.module, 1u);
        mmgr_line_put(&engine_note.line, " at site ");
        mmgr_line_decimal(&engine_note.line, error.site, 1u);
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
    }
    for (unsigned int pair = 0u; ok && (pair < linked); pair += 1u)
    {
        if (chosen[pair] != 0u)
        {
            earlier->after[before[pair]] = after[pair];
            later->before[after[pair]] = before[pair];
        }
    }
    platform_cell_released(peaks_before, platform_place_g_program_owner);
    platform_cell_released(peaks_after, platform_place_g_program_owner);
    platform_cell_released(counts, platform_place_g_program_owner);
    platform_cell_released(before, platform_place_g_program_owner);
    platform_cell_released(after, platform_place_g_program_owner);
    platform_cell_released(weights, platform_place_g_program_owner);
    platform_cell_released(chosen, platform_place_g_program_owner);
    return ok;
}

// the verdicts over every body of `own`, with its partners read from `before` and `after`. Either can be `own` itself,
// with its level-0 body located in it. The verdicts run on the device and on the host, which must agree word for word.
// `counted` takes how many lanes are truthy for each verdict. `truthy[output]`, where it is not EMBED_NULL, takes 1 for
// each lane truthy on it
static int knee_rung_verdicts(const KneeRung *own, const KneeRung *before, const unsigned int *before_index,
                              const KneeRung *after, const unsigned int *after_index, unsigned long long rise,
                              unsigned long long fall, const MaxTreeLayout *layout,
                              unsigned long long counted[KNEE_LADDER_OUTPUTS],
                              unsigned char *const truthy[KNEE_LADDER_OUTPUTS], EngineError *error)
{
    counted[KNEE_LADDER_ROSE] = 0ULL;
    counted[KNEE_LADDER_PEAKED] = 0ULL;
    if (own->count == 0u)
    {
        return 1;
    }
    if ((rise > 0xFFFFFFFFULL) || (fall > 0xFFFFFFFFULL))
    {
        return 0;
    }
    unsigned int steps = 0u;
    unsigned int outputs[KNEE_LADDER_OUTPUTS];
    // the check above refuses a gain difference past 32 bits, and the difference re-signs exactly
    EngineRecordStep *const program = knee_ladder_program((unsigned int)rise, (unsigned int)fall, &steps, outputs);
    unsigned int output_offset[KNEE_LADDER_OUTPUTS] = {0u, 0u};
    unsigned int output_bits[KNEE_LADDER_OUTPUTS] = {0u, 0u};
    EngineRecordRequest encode;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &encode, .bytes = EMBED_SIZEOF(encode), .val = 0);
    encode.steps = program;
    encode.count = steps;
    encode.field_bits = layout->bits;
    encode.field_offset = layout->offset;
    encode.fields = MAX_TREE_FIELDS;
    for (unsigned int member = 0u; member < KNEE_LADDER_MEMBERS; member += 1u)
    {
        encode.in_limbs[member] = layout->limbs;
    }
    encode.members = KNEE_LADDER_MEMBERS;
    encode.outputs = outputs;
    encode.output_count = KNEE_LADDER_OUTPUTS;
    encode.output_offset = output_offset;
    encode.output_bits = output_bits;
    CycleRecord *record = EMBED_NULL;
    int ok = (program != EMBED_NULL) && (engine_record_encode(&encode, &record, error) != ENGINE_ERROR);
    const unsigned int out_limbs = ok ? cycle_record_out_limbs(record) : 0u;
    const embed_word lanes = (embed_word)own->count;
    unsigned int *const index =
        (unsigned int *)platform_cell_taken(lanes * KNEE_LADDER_MEMBERS * EMBED_SIZEOF(unsigned int),
                                            platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const device = (unsigned int *)platform_cell_taken(
        (lanes * out_limbs + 1u) * EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const host = (unsigned int *)platform_cell_taken(
        (lanes * out_limbs + 1u) * EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    ok = ok && (index != EMBED_NULL) && (device != EMBED_NULL) && (host != EMBED_NULL);
    for (embed_word lane_index = 0u; ok && (lane_index < lanes); lane_index += 1u)
    {
        index[(lane_index * KNEE_LADDER_MEMBERS) + KNEE_LADDER_OWN] = (unsigned int)lane_index;
        index[(lane_index * KNEE_LADDER_MEMBERS) + KNEE_LADDER_BEFORE] = before_index[lane_index];
        index[(lane_index * KNEE_LADDER_MEMBERS) + KNEE_LADDER_AFTER] = after_index[lane_index];
    }
    unsigned long long device_us = 0ULL;
    unsigned long long host_us = 0ULL;
    EngineRecordSweep sweep = {record,
                               {own->magnitudes, before->magnitudes, after->magnitudes},
                               {(unsigned long long)own->count + 1ULL, (unsigned long long)before->count + 1ULL,
                                (unsigned long long)after->count + 1ULL},
                               index,
                               (unsigned long long)lanes,
                               device,
                               &device_us,
                               error};
    if (!ok)
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "  the verdicts did not encode (");
        mmgr_line_decimal(&engine_note.line, steps, 1u);
        mmgr_line_put(&engine_note.line, " steps, type ");
        mmgr_line_decimal(&engine_note.line, error->type, 1u);
        mmgr_line_put(&engine_note.line, ", module ");
        mmgr_line_decimal(&engine_note.line, error->module, 1u);
        mmgr_line_put(&engine_note.line, ", site ");
        mmgr_line_decimal(&engine_note.line, error->site, 1u);
        mmgr_line_put(&engine_note.line, ")");
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
    }
    const long swept = ok ? engine_record_sweep(&sweep) : -1L;
    sweep.records = host;
    sweep.sweep_microseconds = &host_us;
    const long proved = (swept == (long)lanes) ? engine_record_host(&encode, &sweep) : -1L;
    const int same =
        (proved == (long)lanes) && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = device, .other = host,
                                               .bytes = lanes * out_limbs * EMBED_SIZEOF(unsigned int)) == 0);
    if (ok && !same)
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "  the verdicts over ");
        mmgr_line_decimal(&engine_note.line, lanes, 1u);
        mmgr_line_put(&engine_note.line, " lanes: device ");
        mmgr_line_decimal_signed(&engine_note.line, swept);
        mmgr_line_put(&engine_note.line, ", host ");
        mmgr_line_decimal_signed(&engine_note.line, proved);
        mmgr_line_put(&engine_note.line, ", ");
        mmgr_line_put(&engine_note.line, (proved == (long)lanes) ? "they differ" : "not both ran");
        mmgr_line_put(&engine_note.line, " (type ");
        mmgr_line_decimal(&engine_note.line, error->type, 1u);
        mmgr_line_put(&engine_note.line, ", module ");
        mmgr_line_decimal(&engine_note.line, error->module, 1u);
        mmgr_line_put(&engine_note.line, ", site ");
        mmgr_line_decimal(&engine_note.line, error->site, 1u);
        mmgr_line_put(&engine_note.line, ")");
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
    }
    ok = ok && same;
    for (embed_word lane_index = 0u; ok && (lane_index < lanes); lane_index += 1u)
    {
        for (unsigned int output = 0u; output < KNEE_LADDER_OUTPUTS; output += 1u)
        {
            const unsigned int verdict =
                (knee_field_low(&device[lane_index * out_limbs], output_offset[output], output_bits[output]) != 0ULL)
                    ? 1u
                    : 0u;
            counted[output] += verdict;
            if (truthy[output] != EMBED_NULL)
            {
                truthy[output][lane_index] = (unsigned char)verdict;
            }
        }
    }
    if (record != EMBED_NULL)
    {
        cycle_record_release(record);
    }
    platform_cell_released(program, platform_place_g_program_owner);
    platform_cell_released(index, platform_place_g_program_owner);
    platform_cell_released(device, platform_place_g_program_owner);
    platform_cell_released(host, platform_place_g_program_owner);
    return ok;
}

// a rung's gain exponent: 2 bits for each spaced pair, the smooth's and the background's
static unsigned long long knee_rung_gain(const KneeOrders *orders)
{
    unsigned long long gain = 0ULL;
    for (unsigned int axis = 0u; axis < KNEE_RANK; axis += 1u)
    {
        for (unsigned int spacing = 0u; spacing < ENGINE_SPACINGS; spacing += 1u)
        {
            gain += 2ULL * ((unsigned long long)orders->smooth_spaced[axis][spacing] +
                            orders->background_spaced[axis][spacing]);
        }
    }
    return gain;
}

// the background term's window on an axis: a pair at spacing s widens it by 2 s taps
static unsigned long long knee_rung_window(const KneeOrders *orders, unsigned int axis)
{
    unsigned long long taps = 1ULL;
    for (unsigned int spacing = 0u; spacing < ENGINE_SPACINGS; spacing += 1u)
    {
        taps += (2ULL << spacing) *
                ((unsigned long long)orders->smooth_spaced[axis][spacing] + orders->background_spaced[axis][spacing]);
    }
    return taps;
}

// a series' ladder file, <dir>/<series>.ladder, all of it 32-bit words:
//   - the fields (MAX_TREE_FIELDS), the limbs a body, the rungs, the peaked bodies and the open bodies.
//   - the bits of each field, then the offset of each field.
//   - for each rung, its order on z, y and x, and the low and high words of its gain.
//   - then the magnitudes of the peaked bodies, each in the FRAME field of its rung.
//   - after them, those of the open bodies, the ones that the last rung leaves on the rise.
//
// The function writes the file whole and then renames it
static int knee_ladder_write(const char *dir, const char *name, const MaxTreeLayout *layout,
                             const unsigned int *rung_words, unsigned int rungs, const PlatformArray *magnitudes,
                             embed_word peaked)
{
    char path[PLATFORM_PATH_BYTES];
    char part[PLATFORM_PATH_BYTES];
    VerbaLinea path_line = mmgr_line_over(path, EMBED_SIZEOF(path));
    mmgr_line_put(&path_line, dir);
    mmgr_line_ch(&path_line, '/');
    mmgr_line_put(&path_line, name);
    mmgr_line_put(&path_line, ".ladder");
    const int path_whole = (mmgr_line_finish(&path_line) != 0u);
    VerbaLinea part_line = mmgr_line_over(part, EMBED_SIZEOF(part));
    mmgr_line_put(&part_line, path);
    mmgr_line_put(&part_line, ".part");
    int ok = path_whole && (mmgr_line_finish(&part_line) != 0u);
    PlatformFile *const file = ok ? platform_file_open(part, "wb") : EMBED_NULL;
    // the counts are a series' bodies and rungs, bounded far below 2^32 by the volume's own voxels
    const unsigned int head[5] = {MAX_TREE_FIELDS, layout->limbs, rungs, (unsigned int)peaked,
                                  (unsigned int)(magnitudes->count - peaked)};
    ok = (file != EMBED_NULL) && (platform_file_write_items(head, EMBED_SIZEOF(unsigned int), 5u, file) == 5u) &&
         (platform_file_write_items(layout->bits, EMBED_SIZEOF(unsigned int), MAX_TREE_FIELDS, file) ==
          MAX_TREE_FIELDS) &&
         (platform_file_write_items(layout->offset, EMBED_SIZEOF(unsigned int), MAX_TREE_FIELDS, file) ==
          MAX_TREE_FIELDS) &&
         (platform_file_write_items(rung_words, EMBED_SIZEOF(unsigned int), (embed_word)rungs * 5u, file) ==
          ((embed_word)rungs * 5u));
    // each magnitude read out of its movable cell into one cell of the call, then written: the temporary tier
    unsigned int *const magnitude =
        (unsigned int *)platform_cell_taken((unsigned long long)layout->limbs * EMBED_SIZEOF(unsigned int),
                                            platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    ok = ok && (magnitude != EMBED_NULL);
    for (unsigned long long body = 0ULL; ok && (body < magnitudes->count); body += 1ULL)
    {
        ok = platform_array_read(magnitudes, body, magnitude) &&
             (platform_file_write_items(magnitude, EMBED_SIZEOF(unsigned int), layout->limbs, file) == layout->limbs);
    }
    platform_cell_released(magnitude, platform_place_g_program_owner);
    ok = (file != EMBED_NULL) && (platform_file_close(file) == 0) && ok;
    if (path_whole)
    {
        platform_file_removed(path);
    }
    ok = ok && (platform_file_relocated(part, path) == PLATFORM_MOVE_DONE);
    if (!ok)
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "  ");
        mmgr_line_put(&engine_note.line, path_whole ? path : name);
        mmgr_line_put(&engine_note.line, " was not written");
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
    }
    return ok;
}

#define KNEE_LADDER_RUNGS 32u

// a series' job declares room for KNEE_LADDER_ROOM_BODIES bodies and KNEE_LADDER_ROOM_RUNS overlap runs in every
// thousand voxels. A rung that cuts more bodies, or a link that counts more runs, gives the device back. The ladder
// then requests again with room for what it counted, before it goes on
#define KNEE_LADDER_ROOM_BODIES 20ULL
#define KNEE_LADDER_ROOM_RUNS 450ULL

// the cells the residual's key and a verdict program occupy on the device at most, and the payload of each at most
#define KNEE_LADDER_PROGRAM_CELLS 8ULL
#define KNEE_LADDER_PROGRAM_CELL_BYTES (2ULL << 20u)

// the series that a ladder leaves for the slabs to cut: its ladder occupies more device bytes whole than a series may
// take
#define KNEE_LADDER_WHOLE 2

// how long a ladder's job waits for room where the command line gives no `--waiting`
#define KNEE_LADDER_WAITING_SECONDS 600ULL

// the max device bytes that one series' ladder may declare; the ladder leaves a series past it whole for the slabs
static unsigned long long s_device_cap = 0ULL;

// the bodies a rung and the runs a link may contain under a series' job
typedef struct
{
    unsigned long long bodies;
    unsigned long long runs;
} KneeRoom;

// the device bytes that a series' ladder occupies at once, those of its widest rung. Returns 0 where the ladder reaches
// no rung. The bytes are:
//   - the lanes, the residual and the planes of the unit sweep in the limbs of that rung (engine_residual_bytes).
//   - the max tree over every voxel, with room for its bodies.
//   - the bodies of a rung packed in `limbs` words, with the records of the verdicts.
//   - the packed bodies of each member, and the index of the lanes beside them.
//   - the labels, sign words and runs of the overlap.
static unsigned long long knee_ladder_bytes(const EngineResidualRequest *widest, unsigned long long voxels,
                                            const KneeRoom *room, unsigned int limbs)
{
    if (widest->limbs == 0u)
    {
        return 0ULL;
    }
    const unsigned long long packed = knee_allocation_bytes((room->bodies + 1ULL) * limbs * EMBED_SIZEOF(unsigned int));
    const unsigned long long tree = max_tree_objects_bytes((embed_word)voxels, (embed_word)room->bodies);
    const unsigned long long verdicts =
        packed + (KNEE_LADDER_MEMBERS * packed) +
        knee_allocation_bytes(room->bodies * KNEE_LADDER_MEMBERS * EMBED_SIZEOF(unsigned int));
    // the link of two rungs gives the overlap no lags
    const unsigned long long overlap = body_overlap_bytes(voxels, room->runs, 0ULL);
    return (tree == 0ULL) ? 0ULL
                          : (engine_residual_bytes(widest) + tree + packed + verdicts + overlap +
                             (KNEE_LADDER_PROGRAM_CELLS * platform_cell_bytes(KNEE_LADDER_PROGRAM_CELL_BYTES)));
}

// The widest rung that the ladder of a series can reach, into `widest`, with no limbs where it reaches none. The limbs
// and planes of every rung are at least those of the rung before it. The engine allocates its buffers at the max
// requested. The bytes of the widest rung are the max of the series
static void knee_ladder_widest(const unsigned int extent[KNEE_RANK], const KneeSpacing *spacing,
                               const unsigned int comb[KNEE_RANK], EngineResidualRequest *widest)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = widest, .bytes = EMBED_SIZEOF(*widest), .val = 0);
    for (unsigned int step = 0u; step < KNEE_LADDER_RUNGS; step += 1u)
    {
        KneeOrders orders;
        EngineResidualRequest request;
        unsigned int longer = 0u;
        const int ordered = knee_rung_orders(spacing, 2u << step, comb, &orders);
        for (unsigned int axis = 0u; ordered && (axis < KNEE_RANK); axis += 1u)
        {
            longer |= (unsigned int)(knee_rung_window(&orders, axis) > (unsigned long long)extent[axis]);
        }
        if (!ordered || (longer != 0u) || (knee_rung_request(&orders, extent, &request) == 0u))
        {
            break;
        }
        *widest = request;
    }
}

// the room that a series' ladder requests first
static KneeRoom knee_ladder_room(unsigned long long voxels)
{
    const KneeRoom room = {((voxels * KNEE_LADDER_ROOM_BODIES) + 999ULL) / 1000ULL,
                           ((voxels * KNEE_LADDER_ROOM_RUNS) + 999ULL) / 1000ULL};
    return room;
}

// The most device bytes that the ladder of a series can request. Each body and each run of the overlap holds a voxel or
// more. The room that a rung counts is thus at max the voxels, and s_device_cap bounds each request. 0 where the first
// request is past the cap, or where the ladder reaches no rung
static unsigned long long knee_ladder_most(const KneeSeries *series, const KneeSpacing *spacing,
                                           const unsigned int comb[KNEE_RANK])
{
    const unsigned int extent[KNEE_RANK] = {(unsigned int)series->extent[1], (unsigned int)series->extent[2],
                                            (unsigned int)series->extent[3]};
    const unsigned long long voxels = (unsigned long long)extent[0] * extent[1] * extent[2];
    MaxTreeLayout layout;
    max_tree_layout(extent[0], extent[1], extent[2], KNEE_LADDER_RUNGS, 1u, &layout);
    EngineResidualRequest widest;
    knee_ladder_widest(extent, spacing, comb, &widest);
    const KneeRoom first = knee_ladder_room(voxels);
    if (knee_ladder_bytes(&widest, voxels, &first, layout.limbs) > s_device_cap)
    {
        return 0ULL;
    }
    const KneeRoom whole = {voxels, voxels};
    const unsigned long long most = knee_ladder_bytes(&widest, voxels, &whole, layout.limbs);
    return (most > s_device_cap) ? s_device_cap : most;
}

// the engine's buffers go with the job: the process allocates nothing on the device between jobs. The overlap holds
// no cell past its call
static int knee_ladder_release(unsigned long long declared, KneeJob *job)
{
    engine_resident_release();
    return (declared == 0ULL) || knee_job_release("knee ladder", job);
}

// The engine's lanes, residual and check for the widest rung, and the max tree's cells for the room's bodies. The
// call takes each one time, right after the job. The call refuses a rung that counts more than the room, and the
// ladder requests again. The overlap takes its cells in each call. 1, or 0 where the pool cannot meet them
static int knee_ladder_reserve(const EngineResidualRequest *widest, unsigned long long voxels, const KneeRoom *room)
{
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    EngineResidualRequest reserved = *widest;
    reserved.error = &error;
    return (engine_residual_reserve(&reserved) == 0L) &&
           max_tree_objects_reserve((embed_word)voxels, (embed_word)room->bodies, &error);
}

// rung k smooths and takes the background at n = 2^(k + 1) on the finest axis (knee_rung_orders). It is a difference of
// smooths, and the double of n on each rung keeps Lindeberg's t / Δt the same on every rung. Each smooth sits as spaced
// pairs, and its bits grow with the count of its pairs.
//
// The ladder cuts a rung into bodies, links it to the rung before, and runs its verdicts. These tell which bodies rose,
// and which bodies of the rung before peaked. The ladder ends where no body rose, where the window of an axis is longer
// than the axis, or where the residual refuses the orders. Each rung is one line. The last line of a series reports why
// it ended and how many bodies are still open. Where `bodies` is not EMBED_NULL, the ladder writes the peaked and open
// bodies there (knee_ladder_write).
//
// The series' job declares every device byte that the ladder occupies at its widest rung (knee_ladder_bytes). The
// series gives the device back before it returns. Where its ladder would declare more than s_device_cap, the ladder
// leaves the series whole for the slabs, and returns KNEE_LADDER_WHOLE
static int knee_ladder_series(const KneeSeries *series, const KneeSpacing *spacing, const unsigned int comb[KNEE_RANK],
                              const char *bodies, PlatformText *text)
{
    const unsigned int extent[KNEE_RANK] = {(unsigned int)series->extent[1], (unsigned int)series->extent[2],
                                            (unsigned int)series->extent[3]};
    const unsigned long long voxels = (unsigned long long)extent[0] * extent[1] * extent[2];
    MaxTreeLayout layout;
    max_tree_layout(extent[0], extent[1], extent[2], KNEE_LADDER_RUNGS, 1u, &layout);
    EngineResidualRequest widest;
    knee_ladder_widest(extent, spacing, comb, &widest);
    KneeRoom room = knee_ladder_room(voxels);
    // a ladder with no rung to reach ends before it allocates anything on the device, and requests no job
    unsigned long long declared = knee_ladder_bytes(&widest, voxels, &room, layout.limbs);
    if (declared > s_device_cap)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  ");
            mmgr_line_put(&engine_note.line, series->name);
            mmgr_line_put(&engine_note.line, ": its ladder occupies ");
            mmgr_line_decimal(&engine_note.line, declared, 1u);
            mmgr_line_put(&engine_note.line, " device bytes whole, past the ");
            mmgr_line_decimal(&engine_note.line, s_device_cap, 1u);
            mmgr_line_put(&engine_note.line, " a series may take; it is left for the slabs");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return KNEE_LADDER_WHOLE;
    }
    EngineSignum root;
    unsigned short *const volume = knee_load(series, &root, EMBED_NULL);
    if (volume == EMBED_NULL)
    {
        return 0;
    }
    unsigned long long shape[KNEE_RANK];
    knee_shape(series, shape);
    KneeJob job;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &job, .bytes = EMBED_SIZEOF(job), .val = 0);
    if ((declared != 0ULL) && !knee_job_submit("knee ladder", shape, declared, &job))
    {
        platform_cell_released(volume, platform_place_g_program_owner);
        return 0;
    }
    if ((declared != 0ULL) && !knee_ladder_reserve(&widest, voxels, &room))
    {
        (void)knee_ladder_release(declared, &job);
        platform_cell_released(volume, platform_place_g_program_owner);
        return 0;
    }
    KneeRung rungs[3];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = rungs, .bytes = EMBED_SIZEOF(rungs), .val = 0);
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    int ok = 1;
    int left_whole = 0;
    int series_ok = 1;
    const char *ended = "no body rose";
    unsigned long long open = 0ULL;
    unsigned long long runs = 0ULL;
    unsigned int made = 0u;
    // The magnitudes grow rung by rung, between the cells of each rung: the movable tier
    PlatformArray magnitudes;
    platform_array_begun(&magnitudes, (unsigned long long)layout.limbs * EMBED_SIZEOF(unsigned int),
                         platform_place_g_program_owner, PLATFORM_TIER_MOVABLE);
    unsigned int rung_words[KNEE_LADDER_RUNGS * 5u];
    unsigned char *last_rose = EMBED_NULL;
    const KneeRung *last = EMBED_NULL;
    for (unsigned int step = 0u; ok && (step < KNEE_LADDER_RUNGS); step += 1u)
    {
        KneeRung *const here = &rungs[step % 3u];
        KneeRung *const before = &rungs[(step + 2u) % 3u];
        KneeRung *const earliest = &rungs[(step + 1u) % 3u];
        knee_rung_release(here);
        if (!knee_rung_orders(spacing, 2u << step, comb, &here->orders))
        {
            ended = "the spacing does not carry";
            ok = 0;
            break;
        }
        unsigned int longer = 0u;
        for (unsigned int axis = 0u; axis < KNEE_RANK; axis += 1u)
        {
            longer |= (unsigned int)(knee_rung_window(&here->orders, axis) > (unsigned long long)extent[axis]);
        }
        EngineError refusal;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &refusal, .bytes = EMBED_SIZEOF(refusal), .val = 0);
        if (longer != 0u)
        {
            ended = "a window is longer than its axis";
            break;
        }
        if (!knee_rung_valid(&here->orders, &refusal))
        {
            ended = "the residual refuses the orders";
            break;
        }
        const unsigned long long mark = knee_now_microseconds();
        here->gain = knee_rung_gain(&here->orders);
        const int cut = knee_rung_cut(volume, extent, &layout, step, here, &error);
        if (cut < 0)
        {
            ended = "the residual refuses the orders on this extent";
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
            engine_error_clear();
            break;
        }
        ok = (cut > 0) && ((step == 0u) || knee_rung_link(before, here, extent, &runs));
        if (ok && (((unsigned long long)here->count > room.bodies) || (runs > room.runs)))
        {
            // the ladder cut and linked the rung, and its bodies and links are on the host. The job gives the device
            // back and requests it again with room for what the rung counted, before the verdicts go on
            room.bodies = ((unsigned long long)here->count > room.bodies) ? here->count : room.bodies;
            room.runs = (runs > room.runs) ? runs : room.runs;
            series_ok = knee_ladder_release(declared, &job);
            declared = knee_ladder_bytes(&widest, voxels, &room, layout.limbs);
            left_whole = series_ok && (declared > s_device_cap);
            {
                EngineNote engine_note;
                engine_note_begun(&engine_note);
                mmgr_line_put(&engine_note.line, "  ");
                mmgr_line_put(&engine_note.line, series->name);
                mmgr_line_put(&engine_note.line, ": rung ");
                mmgr_line_decimal(&engine_note.line, step, 1u);
                mmgr_line_put(&engine_note.line, " requests again with room for ");
                mmgr_line_decimal(&engine_note.line, room.bodies, 1u);
                mmgr_line_put(&engine_note.line, " bodies and ");
                mmgr_line_decimal(&engine_note.line, room.runs, 1u);
                mmgr_line_put(&engine_note.line, " runs, ");
                mmgr_line_decimal(&engine_note.line, declared, 1u);
                mmgr_line_put(&engine_note.line, " device bytes");
                mmgr_line_ch(&engine_note.line, '\n');
                engine_note_written(&engine_note);
            }
            series_ok = series_ok && !left_whole && knee_job_submit("knee ladder", shape, declared, &job);
            if (!series_ok)
            {
                ended = left_whole ? "the room it counted is past what a series may take" : "its job was not taken";
                ok = 0;
                break;
            }
            if (!knee_ladder_reserve(&widest, voxels, &room))
            {
                (void)knee_ladder_release(declared, &job);
                declared = 0ULL;
                ended = "the engine's cells were not taken";
                ok = 0;
                break;
            }
        }
        for (unsigned int body = 0u; ok && (step == 0u) && (body < here->count); body += 1u)
        {
            here->before[body] = here->count;
        }
        for (unsigned int body = 0u; ok && (body < here->count); body += 1u)
        {
            here->after[body] = here->count;
        }
        // the rung's own: each body against its partner before, with no partner after
        unsigned long long own_counted[KNEE_LADDER_OUTPUTS] = {0ULL, 0ULL};
        unsigned char *const rose =
            ok ? (unsigned char *)platform_cell_cleared((embed_word)here->count + 1u, 1u,
                                                        platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
               : EMBED_NULL;
        unsigned char *const own_truthy[KNEE_LADDER_OUTPUTS] = {rose, EMBED_NULL};
        ok = ok && (rose != EMBED_NULL) &&
             knee_rung_verdicts(here, (step == 0u) ? here : before, here->before, here, here->after,
                                (step == 0u) ? 0ULL : (here->gain - before->gain), 0ULL, &layout, own_counted,
                                own_truthy, &error);
        // the rung before: each body against both its partners, now that the ladder cut the rung after it. The ladder
        // keeps its peaked bodies
        unsigned long long before_counted[KNEE_LADDER_OUTPUTS] = {0ULL, 0ULL};
        unsigned char *const peaked =
            (ok && (step != 0u))
                ? (unsigned char *)platform_cell_cleared((embed_word)before->count + 1u, 1u,
                                                         platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
                : EMBED_NULL;
        unsigned char *const before_truthy[KNEE_LADDER_OUTPUTS] = {EMBED_NULL, peaked};
        ok = ok && ((step == 0u) ||
                    ((peaked != EMBED_NULL) &&
                     knee_rung_verdicts(before, (step == 1u) ? before : earliest, before->before, here, before->after,
                                        (step == 1u) ? 0ULL : (before->gain - earliest->gain),
                                        here->gain - before->gain, &layout, before_counted, before_truthy, &error)));
        for (unsigned int body = 0u; ok && (step != 0u) && (body < before->count); body += 1u)
        {
            ok = (peaked[body] == 0u) ||
                 platform_array_appended(&magnitudes, &before->magnitudes[(embed_word)body * layout.limbs]);
        }
        platform_cell_released(peaked, platform_place_g_program_owner);
        if (!ok)
        {
            platform_cell_released(rose, platform_place_g_program_owner);
            ended = "a rung did not run";
            break;
        }
        platform_cell_released(last_rose, platform_place_g_program_owner);
        last_rose = rose;
        last = here;
        rung_words[(step * 5u) + 0u] = here->orders.order[0];
        rung_words[(step * 5u) + 1u] = here->orders.order[1];
        rung_words[(step * 5u) + 2u] = here->orders.order[2];
        rung_words[(step * 5u) + 3u] = (unsigned int)(here->gain & 0xFFFFFFFFULL);
        rung_words[(step * 5u) + 4u] = (unsigned int)(here->gain >> 32u);
        made = step + 1u;
        open = own_counted[KNEE_LADDER_ROSE];
        VerbaLinea *const line = &text->line;
        mmgr_line_put(line, series->name);
        mmgr_line_ch(line, '\t');
        mmgr_line_decimal(line, step, 1u);
        for (unsigned int axis = 0u; axis < KNEE_RANK; axis += 1u)
        {
            mmgr_line_ch(line, '\t');
            mmgr_line_decimal(line, here->orders.order[axis], 1u);
        }
        mmgr_line_ch(line, '\t');
        mmgr_line_decimal(line, here->count, 1u);
        mmgr_line_ch(line, '\t');
        mmgr_line_decimal(line, own_counted[KNEE_LADDER_ROSE], 1u);
        mmgr_line_ch(line, '\t');
        mmgr_line_decimal(line, before_counted[KNEE_LADDER_PEAKED], 1u);
        mmgr_line_ch(line, '\t');
        mmgr_line_decimal(line, knee_now_microseconds() - mark, 1u);
        mmgr_line_ch(line, '\n');
        ok = mmgr_line_ok(line) != 0;
        if (open == 0ULL)
        {
            break;
        }
    }
    const int released = !series_ok || knee_ladder_release(declared, &job);
    // the ladder keeps the bodies that the last rung leaves on the rise, after the peaked ones
    const embed_word peaked_count = (embed_word)magnitudes.count;
    for (unsigned int body = 0u; ok && (last != EMBED_NULL) && (body < last->count); body += 1u)
    {
        ok = (last_rose[body] == 0u) ||
             platform_array_appended(&magnitudes, &last->magnitudes[(embed_word)body * layout.limbs]);
    }
    const int written = ok && ((bodies == EMBED_NULL) || knee_ladder_write(bodies, series->name, &layout, rung_words,
                                                                           made, &magnitudes, peaked_count));
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        knee_rung_release(&rungs[at]);
    }
    platform_cell_released(last_rose, platform_place_g_program_owner);
    platform_array_ended(&magnitudes);
    platform_cell_released(volume, platform_place_g_program_owner);
    if (left_whole)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  ");
            mmgr_line_put(&engine_note.line, series->name);
            mmgr_line_put(&engine_note.line, ": its ladder occupies ");
            mmgr_line_decimal(&engine_note.line, declared, 1u);
            mmgr_line_put(&engine_note.line, " device bytes whole, past the ");
            mmgr_line_decimal(&engine_note.line, s_device_cap, 1u);
            mmgr_line_put(&engine_note.line, " a series may take; it is left for the slabs");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        platform_text_reset(text);
        return KNEE_LADDER_WHOLE;
    }
    if (!ok || !released || !written)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  ");
            mmgr_line_put(&engine_note.line, series->name);
            mmgr_line_put(&engine_note.line, ": the ladder did not run: ");
            mmgr_line_put(&engine_note.line, ended);
            mmgr_line_put(&engine_note.line, " (type ");
            mmgr_line_decimal(&engine_note.line, error.type, 1u);
            mmgr_line_put(&engine_note.line, ", module ");
            mmgr_line_decimal(&engine_note.line, error.module, 1u);
            mmgr_line_put(&engine_note.line, ", site ");
            mmgr_line_decimal(&engine_note.line, error.site, 1u);
            mmgr_line_put(&engine_note.line, ")");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 0;
    }
    VerbaLinea *const line = &text->line;
    mmgr_line_put(line, series->name);
    mmgr_line_put(line, "\tend\t");
    mmgr_line_decimal(line, made, 1u);
    mmgr_line_ch(line, '\t');
    mmgr_line_put(line, ended);
    mmgr_line_ch(line, '\t');
    mmgr_line_decimal(line, open, 1u);
    mmgr_line_ch(line, '\t');
    mmgr_line_decimal(line, peaked_count, 1u);
    mmgr_line_ch(line, '\n');
    return mmgr_line_ok(line) != 0;
}

// the ladder over a set: each series' P from the readings, and its voxel from the spacing. The run writes the lines of
// one series together once its ladder ends, and the file of its bodies in `--bodies` (knee_ladder_write), a directory
// that exists. The run reports a series with no reading or no spacing on an axis, and leaves it out.
//
// A series' job declares every device byte that its ladder occupies (knee_ladder_bytes), and the engine frees them
// before the job releases. The run leaves a series whole for the slabs where its ladder declares more than
// `--device-bytes`. That limit is half the memory of the device where the command line does not give it. The run stops
// where a job finds no room in `--waiting` seconds, or where the daemon takes no job. It keeps what it wrote. The wait
// is 600 seconds where the command line does not give it, and 0 waits until the job fits
//
//   `knee_period ladder --readings <periods.tsv> --spacing <spacing.tsv> --set <dir>`
//                      `--out <ladder.tsv> [--bodies <dir>] [--list <file>] [--waiting <seconds>]`
//                      `[--device-bytes <bytes>]`
static int knee_ladder(int argc, char **argv)
{
    const char *readings = EMBED_NULL;
    const char *spacing_path = EMBED_NULL;
    const char *set = EMBED_NULL;
    const char *out = EMBED_NULL;
    const char *list = EMBED_NULL;
    const char *bodies = EMBED_NULL;
    const char *waiting = EMBED_NULL;
    const char *device_bytes = EMBED_NULL;
    for (int at = 1; (at + 1) < argc; at += 2)
    {
        const char *const value = argv[at + 1];
        readings = (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = argv[at], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                               .other = "--readings", .ci = EMBED_FALSE))
                       ? value
                       : readings;
        spacing_path = (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = argv[at], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                   .other = "--spacing", .ci = EMBED_FALSE))
                           ? value
                           : spacing_path;
        set = (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = argv[at], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                          .other = "--set", .ci = EMBED_FALSE))
                  ? value
                  : set;
        out = (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = argv[at], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                          .other = "--out", .ci = EMBED_FALSE))
                  ? value
                  : out;
        list = (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = argv[at], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                           .other = "--list", .ci = EMBED_FALSE))
                   ? value
                   : list;
        bodies = (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = argv[at], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                             .other = "--bodies", .ci = EMBED_FALSE))
                     ? value
                     : bodies;
        waiting = (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = argv[at], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                              .other = "--waiting", .ci = EMBED_FALSE))
                      ? value
                      : waiting;
        device_bytes = (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = argv[at], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                   .other = "--device-bytes", .ci = EMBED_FALSE))
                           ? value
                           : device_bytes;
    }
    if ((readings == EMBED_NULL) || (spacing_path == EMBED_NULL) || (set == EMBED_NULL) || (out == EMBED_NULL))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line,
                          "usage: knee_period ladder --readings <periods.tsv> --spacing "
                          "<spacing.tsv> --set <dir> --out <ladder.tsv> [--bodies <dir>] [--list <file>] [--waiting "
                          "<seconds>] [--device-bytes <bytes>]");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 2;
    }
    // the bytes of the memory of the device, which it answers before the program takes a pool
    PlatformDeviceIdentity identity;
    const int known = platform_device_identity_read(&identity);
    const unsigned long long device_total = (known != 0) ? identity.memory_bytes : 0ULL;
    if (known == 0)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  the device did not report its memory");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 1;
    }
    s_confirming = 1;
    s_waiting = ((waiting != EMBED_NULL) ? (unsigned long long)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg,
                                                                          .src = waiting, .end = EMBED_NULL, .base = 10)
                                         : KNEE_LADDER_WAITING_SECONDS) *
                1000000ULL;
    s_device_cap = (device_bytes != EMBED_NULL)
                       ? (unsigned long long)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = device_bytes,
                                                        .end = EMBED_NULL, .base = 10)
                       : (device_total / 2ULL);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  a series' ladder may declare ");
        mmgr_line_decimal(output_line, s_device_cap, 1u);
        mmgr_line_put(output_line, " device bytes of the device's ");
        mmgr_line_decimal(output_line, device_total, 1u);
        mmgr_line_put(output_line, ", and a job waits ");
        mmgr_line_decimal(output_line, s_waiting / 1000000ULL, 1u);
        mmgr_line_put(output_line, " s for room");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    unsigned long long period_count = 0ULL;
    KneePeriod *const periods = knee_periods_read(readings, &period_count);
    unsigned long long spacing_count = 0ULL;
    KneeSpacing *const spacings = knee_spacings_read(spacing_path, &spacing_count);
    if ((periods == EMBED_NULL) || (spacings == EMBED_NULL))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  ");
            mmgr_line_put(&engine_note.line, readings);
            mmgr_line_put(&engine_note.line, " or ");
            mmgr_line_put(&engine_note.line, spacing_path);
            mmgr_line_put(&engine_note.line, " did not read");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 1;
    }
    PlatformText header;
    platform_text_begun(&header, KNEE_TEXT_BYTES, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    mmgr_line_put(&header.line, "# series\trung\tz\ty\tx\tbodies\trose\tpeaked on the rung before\tmicroseconds\n");
    // The series already written last to the end of the program. No call holds that life: the persistent tier
    KneeLines written;
    int existed = 0;
    if (!mmgr_line_ok(&header.line) || !knee_resume(out, &header, PLATFORM_TIER_PERSISTENT, &written, &existed))
    {
        platform_text_ended(&header);
        return 1;
    }
    if (!knee_written_names(&written, 1))
    {
        knee_lines_released(&written);
        platform_text_ended(&header);
        return 1;
    }
    {
        // the sort of MMgr, a merge through a temporary cell of every element
        void *const sort_scratch =
            platform_cell_taken((unsigned long long)((embed_word)written.count) * (EMBED_SIZEOF(char *)),
                                platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        if (sort_scratch == EMBED_NULL)
        {
            platform_terminal_write(1, "the pool refused the cell of a sort\n", 36ULL);
            platform_process_ended(1);
        }
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = written.lines, .bytes = EMBED_SIZEOF(char *),
                         .scratch = sort_scratch, .count = (embed_word)written.count, .order = knee_text_order);
        platform_cell_released(sort_scratch, platform_place_g_program_owner);
    }
    PlatformFile *const file = platform_file_open(out, "ab");
    const int header_written = (file != EMBED_NULL) && (existed || knee_text_written(&header, file));
    platform_text_ended(&header);
    if (!header_written)
    {
        if (file != EMBED_NULL)
        {
            platform_file_close(file);
        }
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  ");
            mmgr_line_put(&engine_note.line, out);
            mmgr_line_put(&engine_note.line, " did not open for writing");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 1;
    }
    char **names = EMBED_NULL;
    unsigned int count = 0u;
    if (list != EMBED_NULL)
    {
        // The program reads its series names once and keeps them to its end: the persistent tier
        KneeLines listed;
        (void)knee_lines_read(list, PLATFORM_TIER_PERSISTENT, &listed);
        knee_named_lines(&listed);
        names = listed.lines;
        // a list names fewer series than an unsigned int counts
        count = (unsigned int)listed.count;
    }
    else
    {
        count = engine_set_samples(set, &names);
    }
    // the pool holds the load of each series, and the most that its ladder can request
    unsigned long long most = 0ULL;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        KneePeriod period_key;
        const KneePeriod *const period =
            knee_name_copied(period_key.name, names[at])
                ? (const KneePeriod *)platform_sorted_found(&period_key, periods, (embed_word)period_count,
                                                            EMBED_SIZEOF(KneePeriod), knee_period_order)
                : EMBED_NULL;
        KneeSpacing spacing_key;
        const KneeSpacing *const spacing =
            knee_name_copied(spacing_key.name, names[at])
                ? (const KneeSpacing *)platform_sorted_found(&spacing_key, spacings, (embed_word)spacing_count,
                                                             EMBED_SIZEOF(KneeSpacing), knee_spacing_order)
                : EMBED_NULL;
        KneeSeries series;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &series, .bytes = EMBED_SIZEOF(series), .val = 0);
        series.set = set;
        series.name = names[at];
        EngineError error;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
        // the loop below leaves out a series with no reading, no whole spacing or no head
        if ((period == EMBED_NULL) || (spacing == EMBED_NULL) || (spacing->present[0] == 0u) ||
            (spacing->present[1] == 0u) || (spacing->present[2] == 0u) ||
            (engine_iapx_head(set, names[at], series.extent, &error) != 0L))
        {
            continue;
        }
        const unsigned long long loaded = knee_load_bytes(&series);
        const unsigned long long laddered = knee_ladder_most(&series, spacing, period->period);
        most = (loaded > most) ? loaded : most;
        most = (laddered > most) ? laddered : most;
    }
    engine_error_clear();
    if (!knee_pool_taken(most))
    {
        platform_file_close(file);
        return 1;
    }
    unsigned int ran = 0u;
    unsigned int left = 0u;
    unsigned int failed = 0u;
    unsigned int left_whole = 0u;
    int stopped = 0;
    for (unsigned int at = 0u; (stopped == 0) && (at < count); at += 1u)
    {
        if ((written.count != 0ULL) && (platform_sorted_found(&names[at], written.lines, (embed_word)written.count,
                                                              EMBED_SIZEOF(char *), knee_text_order) != EMBED_NULL))
        {
            continue;
        }
        KneePeriod period_key;
        const KneePeriod *const period =
            knee_name_copied(period_key.name, names[at])
                ? (const KneePeriod *)platform_sorted_found(&period_key, periods, (embed_word)period_count,
                                                            EMBED_SIZEOF(KneePeriod), knee_period_order)
                : EMBED_NULL;
        KneeSpacing spacing_key;
        const KneeSpacing *const spacing =
            knee_name_copied(spacing_key.name, names[at])
                ? (const KneeSpacing *)platform_sorted_found(&spacing_key, spacings, (embed_word)spacing_count,
                                                             EMBED_SIZEOF(KneeSpacing), knee_spacing_order)
                : EMBED_NULL;
        KneeSeries series;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &series, .bytes = EMBED_SIZEOF(series), .val = 0);
        series.set = set;
        series.name = names[at];
        EngineError error;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
        const int whole = (spacing != EMBED_NULL) && (spacing->present[0] != 0u) && (spacing->present[1] != 0u) &&
                          (spacing->present[2] != 0u);
        if ((period == EMBED_NULL) || !whole || (engine_iapx_head(set, names[at], series.extent, &error) != 0L) ||
            (series.extent[0] != 1ULL))
        {
            left += 1u;
            {
                VerbaLinea *const output_line = platform_line_out();
                mmgr_line_put(output_line, "  left out  ");
                mmgr_line_put(output_line, names[at]);
                mmgr_line_put(output_line, "  (");
                mmgr_line_put(output_line, (period == EMBED_NULL)
                                               ? "no reading"
                                               : (!whole ? "a spacing not bounded" : "the head did not read"));
                mmgr_line_put(output_line, ")");
                mmgr_line_ch(output_line, '\n');
                platform_line_out_ended();
            }
            continue;
        }
        // The lines of the series grow rung by rung, between the cells of each rung, and outlast the call that writes
        // them: the movable tier
        PlatformText text;
        platform_text_begun(&text, KNEE_TEXT_BYTES, platform_place_g_program_owner, PLATFORM_TIER_MOVABLE);
        const int laddered = knee_ladder_series(&series, spacing, period->period, bodies, &text);
        if (laddered == KNEE_LADDER_WHOLE)
        {
            left_whole += 1u;
        }
        else if ((laddered != 0) && knee_text_written(&text, file))
        {
            platform_file_flush(file);
            ran += 1u;
            {
                VerbaLinea *const output_line = platform_line_out();
                mmgr_line_put(output_line, platform_text_bytes(&text));
                platform_line_out_ended();
            }
        }
        else
        {
            failed += 1u;
        }
        platform_text_ended(&text);
        if (s_refused != 0)
        {
            stopped = 1;
            {
                EngineNote engine_note;
                engine_note_begun(&engine_note);
                mmgr_line_put(&engine_note.line, "  the ladder stops at ");
                mmgr_line_put(&engine_note.line, names[at]);
                mmgr_line_put(&engine_note.line, " and gives the device up: its job was not taken");
                mmgr_line_ch(&engine_note.line, '\n');
                engine_note_written(&engine_note);
            }
        }
    }
    platform_file_close(file);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  the ladder is ");
        mmgr_line_put(output_line, (stopped != 0) ? "stopped" : "done");
        mmgr_line_put(output_line, ": ");
        mmgr_line_decimal(output_line, count, 1u);
        mmgr_line_put(output_line, " series, ");
        mmgr_line_decimal(output_line, ran, 1u);
        mmgr_line_put(output_line, " run, ");
        mmgr_line_decimal(output_line, left, 1u);
        mmgr_line_put(output_line, " left out, ");
        mmgr_line_decimal(output_line, left_whole, 1u);
        mmgr_line_put(output_line, " left for the slabs, ");
        mmgr_line_decimal(output_line, failed, 1u);
        mmgr_line_put(output_line, " did not run");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return ((failed == 0u) && (stopped == 0)) ? 0 : 1;
}

int program_main(int argc, char **argv)
{
    if ((argc > 1) && (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = argv[1], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                  .other = "ingest", .ci = EMBED_FALSE)))
    {
        // other work shares the card: the ingest runs below every normal process
        platform_process_priority(PLATFORM_PRIORITY_GUEST);
        platform_line_out_every_write();
        return knee_ingest(argc - 1, argv + 1);
    }
    if ((argc > 1) && (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = argv[1], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                  .other = "flatten", .ci = EMBED_FALSE)))
    {
        platform_process_priority(PLATFORM_PRIORITY_GUEST);
        platform_line_out_every_write();
        return knee_flatten(argc - 1, argv + 1);
    }
    if ((argc > 1) && (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = argv[1], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                  .other = "spacing", .ci = EMBED_FALSE)))
    {
        platform_process_priority(PLATFORM_PRIORITY_GUEST);
        platform_line_out_every_write();
        return knee_spacing(argc - 1, argv + 1);
    }
    if ((argc > 1) && (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = argv[1], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                  .other = "ladder", .ci = EMBED_FALSE)))
    {
        platform_process_priority(PLATFORM_PRIORITY_GUEST);
        platform_line_out_every_write();
        return knee_ladder(argc - 1, argv + 1);
    }
    const char *out = EMBED_NULL;
    int first_set = 1;
    while ((first_set + 1) < argc)
    {
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = argv[first_set], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = "--out", .ci = EMBED_FALSE))
        {
            out = argv[first_set + 1];
        }
        else
        {
            break;
        }
        first_set += 2;
    }
    if ((out == EMBED_NULL) || (first_set >= argc))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "usage: knee_period --out <dir> <set> [<set> ...]");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 2;
    }
    // other work shares the card: this pass runs below every normal process
    platform_process_priority(PLATFORM_PRIORITY_GUEST);
    platform_line_out_every_write();

    // every series of every set, in the sets' order and each set's own sorted order
    KneeRun run;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &run, .bytes = EMBED_SIZEOF(run), .val = 0);
    // the first_set check above leaves one set or more
    const embed_word set_count = (embed_word)(argc - first_set);
    // Each set lists its names once, and the series take their cell once at the sum of the counts. The lists and the
    // series last to the end of the program: the persistent tier
    KneeListing *const listings = (KneeListing *)platform_cell_cleared(
        set_count, EMBED_SIZEOF(KneeListing), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    if (listings == EMBED_NULL)
    {
        return 1;
    }
    unsigned long long series_count = 0ULL;
    for (embed_word set_at = 0u; set_at < set_count; set_at += 1u)
    {
        listings[set_at].count = engine_set_samples(argv[first_set + (int)set_at], &listings[set_at].names);
        series_count += listings[set_at].count;
    }
    run.series = (KneeSeries *)platform_cell_taken((series_count + 1ULL) * EMBED_SIZEOF(KneeSeries),
                                                   platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    if (run.series == EMBED_NULL)
    {
        return 1;
    }
    for (int set = first_set; set < argc; set += 1)
    {
        char **const names = listings[set - first_set].names;
        const unsigned int count = listings[set - first_set].count;
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            KneeSeries *const series = &run.series[run.count];
            EMBED_CALL(memor.set, MemoriaCfg, .dst = series, .bytes = EMBED_SIZEOF(*series), .val = 0);
            series->set = argv[set];
            series->name = names[at];
            EngineError error;
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
            if (engine_iapx_head(argv[set], names[at], series->extent, &error) != 0L)
            {
                {
                    EngineNote engine_note;
                    engine_note_begun(&engine_note);
                    mmgr_line_put(&engine_note.line, "  ");
                    mmgr_line_put(&engine_note.line, argv[set]);
                    mmgr_line_put(&engine_note.line, "/");
                    mmgr_line_put(&engine_note.line, names[at]);
                    mmgr_line_put(&engine_note.line, ": the head did not read");
                    mmgr_line_ch(&engine_note.line, '\n');
                    engine_note_written(&engine_note);
                }
                return 1;
            }
            if (series->extent[0] != 1ULL)
            {
                {
                    EngineNote engine_note;
                    engine_note_begun(&engine_note);
                    mmgr_line_put(&engine_note.line, "  ");
                    mmgr_line_put(&engine_note.line, argv[set]);
                    mmgr_line_put(&engine_note.line, "/");
                    mmgr_line_put(&engine_note.line, names[at]);
                    mmgr_line_put(&engine_note.line, " has ");
                    mmgr_line_decimal(&engine_note.line, series->extent[0], 1u);
                    mmgr_line_put(&engine_note.line, " frames; the knee reads 3 spatial axes on one frame");
                    mmgr_line_ch(&engine_note.line, '\n');
                    engine_note_written(&engine_note);
                }
                return 1;
            }
            run.count += 1ULL;
        }
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            mmgr_line_put(output_line, argv[set]);
            mmgr_line_put(output_line, ": ");
            mmgr_line_decimal(output_line, count, 1u);
            mmgr_line_put(output_line, " series");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
    // The run's index, groups and marks last to the end of the program: the persistent tier
    run.by_name = (KneeSeries **)platform_cell_taken((embed_word)run.count * EMBED_SIZEOF(KneeSeries *),
                                                     platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    run.groups = (KneeGroup *)platform_cell_cleared((embed_word)run.count, EMBED_SIZEOF(KneeGroup),
                                                    platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    run.done = (unsigned char *)platform_cell_cleared((embed_word)run.count * KNEE_RANK, 1u,
                                                      platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    if ((run.count == 0ULL) || (run.by_name == EMBED_NULL) || (run.groups == EMBED_NULL) || (run.done == EMBED_NULL))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  no series, or no room to store them");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 1;
    }
    for (unsigned long long at = 0ULL; at < run.count; at += 1ULL)
    {
        run.by_name[at] = &run.series[at];
    }
    {
        // the sort of MMgr, a merge through a temporary cell of every element
        void *const sort_scratch =
            platform_cell_taken((unsigned long long)((embed_word)run.count) * (EMBED_SIZEOF(KneeSeries *)),
                                platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        if (sort_scratch == EMBED_NULL)
        {
            platform_terminal_write(1, "the pool refused the cell of a sort\n", 36ULL);
            platform_process_ended(1);
        }
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = run.by_name, .bytes = EMBED_SIZEOF(KneeSeries *),
                         .scratch = sort_scratch, .count = (embed_word)run.count, .order = knee_name_order);
        platform_cell_released(sort_scratch, platform_place_g_program_owner);
    }
    for (unsigned long long at = 1ULL; at < run.count; at += 1ULL)
    {
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = run.by_name[at - 1ULL]->name,
                       .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = run.by_name[at]->name, .ci = EMBED_FALSE))
        {
            {
                EngineNote engine_note;
                engine_note_begun(&engine_note);
                mmgr_line_put(&engine_note.line, "  ");
                mmgr_line_put(&engine_note.line, run.by_name[at]->name);
                mmgr_line_put(&engine_note.line, " is named in two sets");
                mmgr_line_ch(&engine_note.line, '\n');
                engine_note_written(&engine_note);
            }
            return 1;
        }
    }

    // the groups, in the order their first series appears
    unsigned int group_count = 0u;
    for (unsigned long long at = 0ULL; at < run.count; at += 1ULL)
    {
        KneeSeries *const series = &run.series[at];
        unsigned int group = 0u;
        while ((group < group_count) &&
               (EMBED_CALL(memor.cmp, MemoriaCfg, .src = run.groups[group].extent, .other = series->extent,
                           .bytes = EMBED_SIZEOF(series->extent)) != 0))
        {
            group += 1u;
        }
        if (group == group_count)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = run.groups[group].extent, .src = series->extent,
                       .bytes = EMBED_SIZEOF(series->extent));
            group_count += 1u;
        }
        series->group = group;
        series->place = run.groups[group].count;
        run.groups[group].count += 1ULL;
    }
    unsigned long long all_draws = 0ULL;
    for (unsigned int group = 0u; group < group_count; group += 1u)
    {
        run.groups[group].draws = KNEE_RANK * run.groups[group].count;
        all_draws += run.groups[group].draws;
    }
    PlatformText header;
    platform_text_begun(&header, KNEE_TEXT_BYTES, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (!knee_header(&header, run.count, run.groups, group_count))
    {
        platform_text_ended(&header);
        return 1;
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, platform_text_bytes(&header));
        platform_line_out_ended();
    }

    // The run takes the pool of the device before it requests the first job. It holds the largest load and the largest
    // period call of the run
    unsigned long long most = 0ULL;
    for (unsigned long long at = 0ULL; at < run.count; at += 1ULL)
    {
        unsigned long long shape[KNEE_RANK];
        knee_shape(&run.series[at], shape);
        const unsigned long long loaded = knee_load_bytes(&run.series[at]);
        const unsigned long long called = knee_period_bytes(shape);
        most = (loaded > most) ? loaded : most;
        most = (called > most) ? called : most;
    }
    if (!knee_pool_taken(most))
    {
        platform_text_ended(&header);
        return 1;
    }

    // the draws: series-major, each crystal loaded once for its rank turns k = place + turn * N
    char draws_path[PLATFORM_PATH_BYTES];
    int draws_existed = 0;
    if (!knee_path(draws_path, out, "draws.tsv") ||
        !knee_resume_taken(draws_path, &header, knee_take_draw, &run, &draws_existed))
    {
        return 1;
    }
    unsigned long long drawn = 0ULL;
    for (unsigned int group = 0u; group < group_count; group += 1u)
    {
        drawn += run.groups[group].drawn;
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  draws: ");
        mmgr_line_decimal(output_line, drawn, 1u);
        mmgr_line_put(output_line, " of ");
        mmgr_line_decimal(output_line, all_draws, 1u);
        mmgr_line_put(output_line, " already written");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    PlatformFile *const draws_file = platform_file_open(draws_path, "ab");
    if ((draws_file == EMBED_NULL) || (!draws_existed && !knee_text_written(&header, draws_file)))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  ");
            mmgr_line_put(&engine_note.line, draws_path);
            mmgr_line_put(&engine_note.line, " did not open for writing");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 1;
    }
    unsigned long long spent = 0ULL;
    unsigned long long calls = 0ULL;
    for (unsigned long long at = 0ULL; at < run.count; at += 1ULL)
    {
        const KneeSeries *const series = &run.series[at];
        KneeGroup *const group = &run.groups[series->group];
        unsigned int left = 0u;
        for (unsigned int turn = 0u; turn < KNEE_RANK; turn += 1u)
        {
            left += (run.done[(at * KNEE_RANK) + turn] == 0u) ? 1u : 0u;
        }
        if (left == 0u)
        {
            continue;
        }
        EngineSignum root;
        unsigned short *const volume = knee_load(series, &root, EMBED_NULL);
        if (volume == EMBED_NULL)
        {
            return 1;
        }
        for (unsigned int turn = 0u; turn < KNEE_RANK; turn += 1u)
        {
            if (run.done[(at * KNEE_RANK) + turn] != 0u)
            {
                continue;
            }
            const unsigned long long draw = series->place + (turn * group->count);
            KneeCall call;
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &call, .bytes = EMBED_SIZEOF(call), .val = 0);
            if (!knee_period_call(series, volume, &root, "knee period draw", draw, EMBED_NULL, &call) ||
                !knee_fold(group, call.heights))
            {
                platform_cell_released(volume, platform_place_g_program_owner);
                return 1;
            }
            {
                mmgr_line_put(platform_file_line(draws_file), series->name);
                mmgr_line_put(platform_file_line(draws_file), "\t");
                mmgr_line_decimal(platform_file_line(draws_file), draw, 1u);
            }
            for (unsigned int axis = 0u; axis < KNEE_RANK; axis += 1u)
            {
                mmgr_line_put(platform_file_line(draws_file), "\t");
                mmgr_line_decimal(platform_file_line(draws_file), call.heights[axis].numerator, 1u);
                mmgr_line_put(platform_file_line(draws_file), "/");
                mmgr_line_decimal(platform_file_line(draws_file), call.heights[axis].denominator, 1u);
            }
            {
                mmgr_line_put(platform_file_line(draws_file), "\t");
                mmgr_line_decimal(platform_file_line(draws_file), call.microseconds, 1u);
                mmgr_line_put(platform_file_line(draws_file), "\n");
            }
            platform_file_flush(draws_file);
            run.done[(at * KNEE_RANK) + turn] = 1u;
            drawn += 1ULL;
            spent += call.microseconds;
            calls += 1ULL;
        }
        platform_cell_released(volume, platform_place_g_program_owner);
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  draws ");
            mmgr_line_decimal(output_line, drawn, 1u);
            mmgr_line_put(output_line, "/");
            mmgr_line_decimal(output_line, all_draws, 1u);
            mmgr_line_put(output_line, "  group ");
            mmgr_line_decimal(output_line, series->group, 1u);
            mmgr_line_put(output_line, "  ");
            mmgr_line_put(output_line, series->name);
            mmgr_line_put(output_line, "  ");
            mmgr_line_decimal(output_line, spent / calls, 1u);
            mmgr_line_put(output_line, " us a call so far");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
    platform_file_close(draws_file);

    // the tops, and the header that the readings come under
    PlatformText tops;
    platform_text_begun(&tops, KNEE_TEXT_BYTES, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    mmgr_line_put(&tops.line, platform_text_bytes(&header));
    int good = 1;
    for (unsigned int group = 0u; good && (group < group_count); group += 1u)
    {
        good = (run.groups[group].drawn == run.groups[group].draws);
        for (unsigned int axis = 0u; good && (axis < KNEE_RANK); axis += 1u)
        {
            mmgr_line_put(&tops.line, "# top ");
            mmgr_line_decimal(&tops.line, group, 1u);
            mmgr_line_put(&tops.line, " axis ");
            mmgr_line_decimal(&tops.line, axis, 1u);
            mmgr_line_ch(&tops.line, ' ');
            mmgr_line_decimal(&tops.line, run.groups[group].top[axis].numerator, 1u);
            mmgr_line_ch(&tops.line, '/');
            mmgr_line_decimal(&tops.line, run.groups[group].top[axis].denominator, 1u);
            mmgr_line_ch(&tops.line, '\n');
            good = mmgr_line_ok(&tops.line) != 0;
        }
    }
    char tops_path[PLATFORM_PATH_BYTES];
    if (!good)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  a group's draws are not all written; no tops are taken");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 1;
    }
    PlatformFile *const tops_file =
        knee_path(tops_path, out, "tops.tsv") ? platform_file_open(tops_path, "wb") : EMBED_NULL;
    if ((tops_file == EMBED_NULL) || !knee_text_written(&tops, tops_file))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  the tops were not written");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 1;
    }
    platform_file_close(tops_file);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, platform_text_bytes(&tops));
        platform_line_out_ended();
    }

    // the readings: every series against its group's tops, with no draws of its own
    EMBED_CALL(memor.set, MemoriaCfg, .dst = run.done, .bytes = (embed_word)run.count * KNEE_RANK, .val = 0);
    PlatformText readings_header;
    platform_text_begun(&readings_header, KNEE_TEXT_BYTES, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    mmgr_line_put(&readings_header.line, platform_text_bytes(&tops));
    mmgr_line_put(&readings_header.line,
                  "# series\tgroup\t(per axis: period\tcandidate\tmargin\tlags\tat\tbeside\tdouble\tbeside "
                  "double)\tmicroseconds\n");
    char readings_path[PLATFORM_PATH_BYTES];
    int readings_existed = 0;
    if (!mmgr_line_ok(&readings_header.line) || !knee_path(readings_path, out, "periods.tsv") ||
        !knee_resume_taken(readings_path, &readings_header, knee_take_reading, &run, &readings_existed))
    {
        return 1;
    }
    unsigned long long read_count = 0ULL;
    for (unsigned long long at = 0ULL; at < run.count; at += 1ULL)
    {
        read_count += run.done[at];
    }
    PlatformFile *const readings_file = platform_file_open(readings_path, "ab");
    if ((readings_file == EMBED_NULL) || (!readings_existed && !knee_text_written(&readings_header, readings_file)))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  ");
            mmgr_line_put(&engine_note.line, readings_path);
            mmgr_line_put(&engine_note.line, " did not open for writing");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 1;
    }
    for (unsigned long long at = 0ULL; at < run.count; at += 1ULL)
    {
        if (run.done[at] != 0u)
        {
            continue;
        }
        const KneeSeries *const series = &run.series[at];
        EngineSignum root;
        unsigned short *const volume = knee_load(series, &root, EMBED_NULL);
        KneeCall call;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &call, .bytes = EMBED_SIZEOF(call), .val = 0);
        if ((volume == EMBED_NULL) ||
            !knee_period_call(series, volume, &root, "knee period read", 0ULL, run.groups[series->group].top, &call))
        {
            platform_cell_released(volume, platform_place_g_program_owner);
            return 1;
        }
        platform_cell_released(volume, platform_place_g_program_owner);
        {
            mmgr_line_put(platform_file_line(readings_file), series->name);
            mmgr_line_put(platform_file_line(readings_file), "\t");
            mmgr_line_decimal(platform_file_line(readings_file), series->group, 1u);
        }
        for (unsigned int axis = 0u; axis < KNEE_RANK; axis += 1u)
        {
            const PeriodAxis *const axis_reading = &call.reading.axis[axis];
            {
                mmgr_line_put(platform_file_line(readings_file), "\t");
                mmgr_line_decimal(platform_file_line(readings_file), axis_reading->period, 1u);
                mmgr_line_put(platform_file_line(readings_file), "\t");
                mmgr_line_decimal(platform_file_line(readings_file), axis_reading->candidate, 1u);
                mmgr_line_put(platform_file_line(readings_file), "\t");
                mmgr_line_decimal(platform_file_line(readings_file), axis_reading->margin.numerator, 1u);
                mmgr_line_put(platform_file_line(readings_file), "/");
                mmgr_line_decimal(platform_file_line(readings_file), axis_reading->margin.denominator, 1u);
                mmgr_line_put(platform_file_line(readings_file), "\t");
                mmgr_line_decimal(platform_file_line(readings_file), axis_reading->lags, 1u);
                mmgr_line_put(platform_file_line(readings_file), "\t");
                mmgr_line_decimal(platform_file_line(readings_file), axis_reading->agreement_at_candidate, 1u);
                mmgr_line_put(platform_file_line(readings_file), "\t");
                mmgr_line_decimal(platform_file_line(readings_file), axis_reading->agreement_beside_candidate, 1u);
                mmgr_line_put(platform_file_line(readings_file), "\t");
                mmgr_line_decimal(platform_file_line(readings_file), axis_reading->agreement_at_double, 1u);
                mmgr_line_put(platform_file_line(readings_file), "\t");
                mmgr_line_decimal(platform_file_line(readings_file), axis_reading->agreement_beside_double, 1u);
            }
        }
        {
            mmgr_line_put(platform_file_line(readings_file), "\t");
            mmgr_line_decimal(platform_file_line(readings_file), call.microseconds, 1u);
            mmgr_line_put(platform_file_line(readings_file), "\n");
        }
        platform_file_flush(readings_file);
        read_count += 1ULL;
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  read ");
            mmgr_line_decimal(output_line, read_count, 1u);
            mmgr_line_put(output_line, "/");
            mmgr_line_decimal(output_line, run.count, 1u);
            mmgr_line_put(output_line, "  ");
            mmgr_line_put(output_line, series->name);
            mmgr_line_put(output_line, "  P ");
            mmgr_line_decimal(output_line, call.reading.axis[0].period, 1u);
            mmgr_line_put(output_line, " ");
            mmgr_line_decimal(output_line, call.reading.axis[1].period, 1u);
            mmgr_line_put(output_line, " ");
            mmgr_line_decimal(output_line, call.reading.axis[2].period, 1u);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
    platform_file_close(readings_file);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  the period pass is done: ");
        mmgr_line_decimal(output_line, drawn, 1u);
        mmgr_line_put(output_line, " draws, ");
        mmgr_line_decimal(output_line, read_count, 1u);
        mmgr_line_put(output_line, " readings");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    platform_text_ended(&readings_header);
    platform_text_ended(&tops);
    platform_text_ended(&header);
    return 0;
}
