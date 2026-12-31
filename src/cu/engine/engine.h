// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
#ifndef ENGINE_H
#define ENGINE_H

#include "platform/platform.h"
#include "engine_config.h"
// the bridges' calls and records, which the engine shares with arto
#include "compute/entry/entry.h"

#include "embed_types.h"

#ifdef __cplusplus
extern "C"
{
#endif

    // A library that the build marks with ENGINE_BUILD_DLL gives the process that loads it each call below
#if defined(ENGINE_BUILD_DLL) && ENGINE_BUILD_DLL && defined(_WIN32)
#define ENGINE_EXPORT __declspec(dllexport)
#else
#define ENGINE_EXPORT
#endif

    ENGINE_EXPORT void engine_percent_of(unsigned long long numerator, unsigned long long denominator,
                                         unsigned long long *percent, unsigned long long *tenth);

    ENGINE_EXPORT int engine_order_keys(const void *left, const void *right);

    ENGINE_EXPORT unsigned int engine_sort_unique(unsigned long long *keys, unsigned int count);

    ENGINE_EXPORT long engine_key_encode(const EngineStep *steps, unsigned int count, CycleKey **key,
                                         EngineError *error);

    ENGINE_EXPORT void engine_key_release(CycleKey *key);

    ENGINE_EXPORT long engine_record_encode(const EngineRecordRequest *request, CycleRecord **record,
                                            EngineError *error);

    typedef struct
    {
        const CycleRecord *record;
        const unsigned int *magnitudes[ENGINE_RECORD_MEMBERS_MAX];
        unsigned long long bodies[ENGINE_RECORD_MEMBERS_MAX];
        const unsigned int *index;
        unsigned long long count;
        unsigned int *records;
        unsigned long long *sweep_microseconds;
        EngineError *error;
    } EngineRecordSweep;

    ENGINE_EXPORT long engine_record_sweep(const EngineRecordSweep *request);

    // The device bytes of a record of a program before it loads, each cell as platform_cell_bytes counts it. They come
    // from the encode and the layout of the host for the same program:
    //
    // - `held`: the persistent cells that the record holds from its load to its release (cycle_record_bytes).
    // - `encode`: the most bytes that engine_record_encode holds at once, the cells of the record among them. That is
    //   the layout of the device, then the record with the lane that its load writes on the device.
    // - `out_limbs`, `members`, `in_limbs`: the sizes of the record, which engine_record_sweep_bytes reads.
    typedef struct
    {
        unsigned long long held;
        unsigned long long encode;
        unsigned int out_limbs;
        unsigned int members;
        unsigned int in_limbs[ENGINE_RECORD_MEMBERS_MAX];
    } EngineRecordBytes;

    // the device bytes of a record of `request` into `bytes`. ENGINE_ERROR where the host does not encode or lay out
    // the program, as engine_record_encode would refuse it
    ENGINE_EXPORT long engine_record_bytes(const EngineRecordRequest *request, EngineRecordBytes *bytes,
                                           EngineError *error);

    // The device bytes of a sweep of `request` over a record of `record`, each cell as platform_cell_bytes counts it.
    // They are the records, each member that no member before it shares, the index, and the cells of the run. The call
    // does not read request->record
    ENGINE_EXPORT unsigned long long engine_record_sweep_bytes(const EngineRecordBytes *record,
                                                               const EngineRecordSweep *request);

    ENGINE_EXPORT long engine_record_host(const EngineRecordRequest *request, const EngineRecordSweep *sweep);

    ENGINE_EXPORT long engine_residual(const EngineResidualRequest *request, const unsigned int **device_residual);

    // the fewest limbs that hold the residual of the request and its sign. The call refuses a request past
    // ENGINE_RESIDUAL_LIMBS
    ENGINE_EXPORT unsigned long long engine_residual_limbs(const EngineResidualRequest *request);

    // the device bytes that engine_residual allocates for the request: its lanes, and its residual in the limbs of the
    // request. Then the check where the engine proves it, and the planes of the unit sweep where the sweep runs
    ENGINE_EXPORT unsigned long long engine_residual_bytes(const EngineResidualRequest *request);

    // The lanes, the residual and the check of engine_residual_bytes, taken once for the request. engine_residual takes
    // them at its own request where nothing holds them. A job of several requests calls this first, with its widest
    // request. The call refuses a later request that needs more than the cells contain, and it takes nothing again. 0,
    // or ENGINE_ERROR with request->error set
    ENGINE_EXPORT long engine_residual_reserve(const EngineResidualRequest *request);

    // frees what the engine allocates on the device between calls:
    //
    // - the lanes, residual and key of the residual, and the residual of the planes
    // - the planes of the unit sweep, and the buffers of the max tree
    // - the pools of the tower and of compression
    //
    // A job calls it before it releases. It allocates no device bytes of its own after
    ENGINE_EXPORT void engine_resident_release(void);

    typedef struct
    {
        const unsigned int *planes;
        unsigned int input_bits;
        unsigned int depth;
        unsigned int height;
        unsigned int width;
        unsigned int smooth_orders[ENGINE_AXES];
        unsigned int background_orders[ENGINE_AXES];
        // the residual's place per axis in half voxels, as EngineResidualRequest's
        int *offset_halves;
        EngineError *error;
        // the comb, as EngineResidualRequest's
        unsigned int comb[ENGINE_AXES];
        // the spaced pairs, as EngineResidualRequest's
        unsigned int smooth_spaced[ENGINE_AXES][ENGINE_SPACINGS];
        unsigned int background_spaced[ENGINE_AXES][ENGINE_SPACINGS];
    } EngineResidualPlanesRequest;

    // the device bytes that engine_residual_planes takes for the request: its planes, its residual, and the planes of
    // the unit sweep. The call does not read request->planes. 0 for a request with no voxels or no bits
    ENGINE_EXPORT unsigned long long engine_residual_planes_bytes(const EngineResidualPlanesRequest *request);

    ENGINE_EXPORT long engine_residual_planes(const EngineResidualPlanesRequest *request,
                                              const unsigned int **device_residual, unsigned int *limbs);

    typedef struct
    {
        EngineResidualRequest residual;
        unsigned int capacity;
        EngineBody *bodies;
        unsigned int *labels;
        unsigned long long *positive_words;
        EngineError *error;
    } EngineBodiesRequest;

    ENGINE_EXPORT long engine_frame_bodies(const EngineBodiesRequest *request, EngineLeaves *leaves);

    typedef struct
    {
        unsigned long long frames;
        unsigned long long proven;
        unsigned long long bodies;
        unsigned long long levels;
    } EngineBodiesResults;

    ENGINE_EXPORT void engine_bodies_results(EngineBodiesResults *results);

    typedef struct
    {
        unsigned long long frames;
        unsigned long long proved_frames;
        unsigned long long differing_frames;
        unsigned long long differing_lanes;
        unsigned long long key_microseconds;
        unsigned long long sweep_microseconds;
    } EngineResidualResults;

    ENGINE_EXPORT void engine_residual_results(EngineResidualResults *results);

    ENGINE_EXPORT void engine_group_voxels(const EngineGroupRequest *request);

    typedef struct
    {
        const char *set;
        char *const *samples;
        unsigned int count;
        EngineError *error;
        EngineSetReport *report;
    } EngineSetRequest;

    typedef struct
    {
        const char *source;
        const char *set;
        char *const *samples;
        unsigned int count;
        const char *axes;
        unsigned int channel;
        EngineError *error;
        EngineSetReport *report;
    } EngineIngestRequest;

    ENGINE_EXPORT long engine_ingest_set(const EngineIngestRequest *request);

    ENGINE_EXPORT int engine_ingest_print(const EngineIngestRequest *request, VerbaLinea *out);

    ENGINE_EXPORT int engine_prove_print(const EngineSetRequest *request, VerbaLinea *out);

    ENGINE_EXPORT long engine_iapx_prove_set(const EngineSetRequest *request);

    ENGINE_EXPORT long engine_iapx_load(const char *set, const char *sample, unsigned long long extent[4],
                                        unsigned short **volume, EngineSignum *root, EngineSideBytes *side,
                                        EngineError *error);

    // the crystal of a sample of a set read, checked against its seal, rebuilt and put back as its parent's array
    ENGINE_EXPORT long engine_view_open(const char *set, const char *sample, EngineView *view, EngineError *error);

    // The bridge from a crystal to its parent: each member of the parent written again under `folder` by its name,
    // byte for byte. The call checks each member's bytes and CRC-32 against the source's before it writes it, and
    // refuses a name that would leave the folder. On Windows it writes each character that Windows refuses in a name
    // as U+F000 plus the character (deps/arto/includes/compute/entry/entry_names.h). A parent whose format has no
    // bridge yet is an error
    ENGINE_EXPORT long engine_parent_write(const char *set, const char *sample, const char *folder, EngineError *error);

    typedef struct
    {
        EngineSetRequest set;
        unsigned int reuse;
    } EngineEntropySetRequest;

    ENGINE_EXPORT long engine_entropy_set(const EngineEntropySetRequest *request);

    ENGINE_EXPORT long engine_entropy_cloud(const char *path, unsigned int *windows, unsigned long long *cloud,
                                            EngineError *error);

    ENGINE_EXPORT long engine_entropy_history_read(const char *path, EngineHistory *history, EngineError *error);

    ENGINE_EXPORT void engine_entropy_history_release(EngineHistory *history);

    ENGINE_EXPORT long engine_bodies_write(const char *set, const char *sample, EngineBodyTable *table,
                                           EngineError *error);

    ENGINE_EXPORT long engine_bodies_read(const char *set, const char *sample, EngineBodyTable *table,
                                          EngineError *error);

    ENGINE_EXPORT void engine_bodies_release(EngineBodyTable *table);

#ifdef __cplusplus
}
#endif

#endif
