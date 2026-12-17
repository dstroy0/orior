// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#ifndef ENGINE_H
#define ENGINE_H

#include "../../../includes/platform/platform.h"
#include "engine_config.h"

#include "embed_types.h"

#ifdef __cplusplus
extern "C"
{
#endif

#define ENGINE_ERROR (-1L)

    void engine_percent_of(unsigned long long numerator, unsigned long long denominator, unsigned long long *percent,
                           unsigned long long *tenth);

    int engine_order_keys(const void *left, const void *right);

    unsigned int engine_sort_unique(unsigned long long *keys, unsigned int count);

    void engine_error_read(EngineError *error);

    void engine_error_clear(void);

    long engine_key_encode(const EngineStep *steps, unsigned int count, CycleKey **key, EngineError *error);

    void engine_key_release(CycleKey *key);

    long engine_record_encode(const EngineRecordRequest *request, CycleRecord **record, EngineError *error);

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

    long engine_record_sweep(const EngineRecordSweep *request);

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
    long engine_record_bytes(const EngineRecordRequest *request, EngineRecordBytes *bytes, EngineError *error);

    // The device bytes of a sweep of `request` over a record of `record`, each cell as platform_cell_bytes counts it.
    // They are the records, each member that no member before it shares, the index, and the cells of the run. The call
    // does not read request->record
    unsigned long long engine_record_sweep_bytes(const EngineRecordBytes *record, const EngineRecordSweep *request);

    long engine_record_host(const EngineRecordRequest *request, const EngineRecordSweep *sweep);

    long engine_residual(const EngineResidualRequest *request, const unsigned int **device_residual);

    // the fewest limbs that hold the residual of the request and its sign. The call refuses a request past
    // ENGINE_RESIDUAL_LIMBS
    unsigned long long engine_residual_limbs(const EngineResidualRequest *request);

    // the device bytes that engine_residual allocates for the request: its lanes, and its residual in the limbs of the
    // request. Then the check where the engine proves it, and the planes of the unit sweep where the sweep runs
    unsigned long long engine_residual_bytes(const EngineResidualRequest *request);

    // The lanes, the residual and the check of engine_residual_bytes, taken once for the request. engine_residual takes
    // them at its own request where nothing holds them. A job of several requests calls this first, with its widest
    // request. A later request that needs more than the cells contain is refused, and nothing is taken again. 0, or
    // ENGINE_ERROR with request->error set
    long engine_residual_reserve(const EngineResidualRequest *request);

    // frees what the engine allocates on the device between calls:
    //
    // - the lanes, residual and key of the residual, and the residual of the planes
    // - the planes of the unit sweep, and the buffers of the max tree
    // - the pools of the tower and of compression
    //
    // A job calls it before it releases. It allocates no device bytes of its own after
    void engine_resident_release(void);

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

    long engine_residual_planes(const EngineResidualPlanesRequest *request, const unsigned int **device_residual,
                                unsigned int *limbs);

    typedef struct
    {
        EngineResidualRequest residual;
        unsigned int capacity;
        EngineBody *bodies;
        unsigned int *labels;
        unsigned long long *positive_words;
        EngineError *error;
    } EngineBodiesRequest;

    long engine_frame_bodies(const EngineBodiesRequest *request, EngineLeaves *leaves);

    typedef struct
    {
        unsigned long long frames;
        unsigned long long proven;
        unsigned long long bodies;
        unsigned long long levels;
    } EngineBodiesResults;

    void engine_bodies_results(EngineBodiesResults *results);

    typedef struct
    {
        unsigned long long frames;
        unsigned long long proved_frames;
        unsigned long long differing_frames;
        unsigned long long differing_lanes;
        unsigned long long key_microseconds;
        unsigned long long sweep_microseconds;
    } EngineResidualResults;

    void engine_residual_results(EngineResidualResults *results);

    void engine_group_voxels(const EngineGroupRequest *request);

    int engine_directories_make(const char *path, int include_last);

    int engine_program_directory(char *out, size_t capacity);

    typedef struct
    {
        unsigned long long placed;
        unsigned long long source_read;
        unsigned long long crystal_written;
        unsigned long long crystal_read;
        unsigned long long sealed;
        unsigned long long floors;
        unsigned long long crystal_bytes;
        // the bytes of the crystal's construction set, 0 where it has none (kcs.h)
        unsigned long long construction_bytes;
        unsigned long long raw_bytes;
        unsigned long long extent[4];
        EngineSignum root;
        EngineSignum rebuilt_root;
        unsigned long long voxels_differ;
        unsigned long long pixels_differ;
        unsigned long long roots_differ;
        unsigned long long extent_differ;
        unsigned long long root_rebuilt;
        // the parent's members that the bridge wrote again from the crystal read back, byte for byte; 0 where the
        // parent's format has no bridge yet
        unsigned long long parent_members;
    } EngineSampleRecord;

    typedef struct
    {
        EngineSampleRecord *samples;
        unsigned long long reached;
        unsigned long long sealed;
        unsigned long long voxels;
        unsigned long long crystal_bytes;
        unsigned long long raw_bytes;
        unsigned long long microseconds;
        EngineSignum set_root;
    } EngineSetReport;

    typedef struct
    {
        const char *set;
        char *const *samples;
        unsigned int count;
        EngineError *error;
        EngineSetReport *report;
    } EngineSetRequest;

    int engine_sample_path(char *out, size_t capacity, const char *set, const char *sample, const char *suffix);

    typedef struct
    {
        const char *path;
        const char *member;
        const char *axes;
        unsigned int channel;
        EngineSideBytes *side;
        unsigned long long *lane_offset;
        // where it is not NULL, the read names the file that it read in the crystal's words, for a bridge to write
        EngineParent *parent;
        EngineError *error;
    } EngineSourceRequest;

    long engine_source_read(const EngineSourceRequest *request, unsigned long long extent[4], unsigned short **volume);

    int engine_source_find(const char *source, const char *sample, char *out, size_t capacity);

    long engine_source_lanes(const char *source, const char *sample, unsigned long long *lanes, EngineError *error);

    // starts to read the span of the sample of an archive source on a thread of its own. It is the span that the next
    // read of that sample requests. The buffer holds one span at a time, and a request for another lets the last one
    // go. A source that is not an archive, or a sample that it does not hold, is an error and allocates nothing
    long engine_source_prefetch(const char *source, const char *sample, EngineError *error);

    unsigned int engine_source_samples(const char *source, char ***names);

    unsigned int engine_set_samples(const char *set, char ***names);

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

    long engine_ingest_set(const EngineIngestRequest *request);

    int engine_ingest_print(const EngineIngestRequest *request, VerbaLinea *out);

    int engine_prove_print(const EngineSetRequest *request, VerbaLinea *out);

    long engine_iapx_head(const char *set, const char *sample, unsigned long long extent[4], EngineError *error);

    // The bits that the crystal spends on a lattice of ints arranged as frames, z, y and x. The lattice goes through
    // the tower and the coder, and the return is the bits of the coder. A value of `2^30` or more in magnitude gives an
    // error, as a coefficient does. It is the price of the noise detector (NoiseCost), which the driver passes. Thus
    // the detector reaches no module but its own.
    long engine_lattice_bits(const int *values, const unsigned long long extent[4], unsigned long long *bits,
                             EngineError *error);

    typedef struct
    {
        unsigned long long nodes;
        unsigned long long edges;
        unsigned long long *node_identity;
        long long *node_place;
        unsigned long long *edge_ends;
    } EngineGeff;

    long engine_geff_read(const char *path, EngineGeff *geff);

    void engine_geff_release(EngineGeff *geff);

    long engine_iapx_prove_set(const EngineSetRequest *request);

    long engine_iapx_load(const char *set, const char *sample, unsigned long long extent[4], unsigned short **volume,
                          EngineSignum *root, EngineSideBytes *side, EngineError *error);

    void engine_side_release(EngineSideBytes *side);

    // A crystal as the array of its parent, as a reader of zarr sees an array. It has the parent's axes in their own
    // order with their sizes, and its element. Its elements are in C order, each with its little end first. A c axis is
    // 1 long, since a crystal holds one channel. The side bytes are the crystal's, and the root its sample's
    typedef struct
    {
        EngineParent parent;
        unsigned int rank;
        unsigned long long sizes[ENGINE_ARRAY_RANK];
        char axes[ENGINE_ARRAY_RANK];
        unsigned int element_bytes;
        EngineElementType element_type;
        unsigned long long count;
        unsigned char *elements;
        EngineSideBytes side;
        EngineSignum root;
    } EngineView;

    // the crystal of a sample of a set read, checked against its seal, rebuilt and put back as its parent's array
    long engine_view_open(const char *set, const char *sample, EngineView *view, EngineError *error);

    void engine_view_release(EngineView *view);

    // The bridge from a crystal to its parent: each member of the parent written again under `folder` by its name,
    // byte for byte. The call checks each member's bytes and CRC-32 against the source's before it writes it, and
    // refuses a name that would leave the folder. On Windows it writes each character that Windows refuses in a name
    // as U+F000 plus the character (engine_names.h). A parent whose format has no bridge yet is an error
    long engine_parent_write(const char *set, const char *sample, const char *folder, EngineError *error);

    typedef struct
    {
        EngineSetRequest set;
        unsigned int reuse;
    } EngineEntropySetRequest;

    long engine_entropy_set(const EngineEntropySetRequest *request);

    long engine_entropy_cloud(const char *path, unsigned int *windows, unsigned long long *cloud, EngineError *error);

    long engine_entropy_history_read(const char *path, EngineHistory *history, EngineError *error);

    void engine_entropy_history_release(EngineHistory *history);

    long engine_bodies_write(const char *set, const char *sample, EngineBodyTable *table, EngineError *error);

    long engine_bodies_read(const char *set, const char *sample, EngineBodyTable *table, EngineError *error);

    void engine_bodies_release(EngineBodyTable *table);

#ifdef __cplusplus
}
#endif

#endif
