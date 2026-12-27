// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// entry.h: the calls and records of the crystal's bridges that a program sees. A program reads a source, writes
// and seals its crystal, and lists a set through them. The engine and arto both call them, and neither one
// holds them. Their names keep the engine_ prefix that their callers already use
#ifndef ENTRY_H
#define ENTRY_H

#include "../../base/error_frame/error_frame.h"
#include "../../base/ingest/ingest.h"
#include "../../file_defs/krep/krep_sections.h"
#include "../../platform/platform.h"

#include "embed_types.h"

#ifdef __cplusplus
extern "C"
{
#endif

    void engine_error_read(EngineError *error);

    void engine_error_clear(void);

    int engine_directories_make(const char *path, int include_last);

    int engine_program_directory(char *out, embed_word capacity);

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
        // the forms that the crystals of the ingest kept, one bit each (EntryForm in entry_crystal.h)
        unsigned long long forms;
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

    int engine_sample_path(char *out, embed_word capacity, const char *set, const char *sample, const char *suffix);

    typedef struct
    {
        const char *path;
        const char *member;
        const char *axes;
        unsigned int channel;
        EngineSideBytes *side;
        unsigned long long *lane_offset;
        // where it is not EMBED_NULL, the read names the file that it read in the crystal's words, for a bridge to
        // write
        EngineParent *parent;
        EngineError *error;
    } EngineSourceRequest;

    long engine_source_read(const EngineSourceRequest *request, unsigned long long extent[4], unsigned short **volume);

    int engine_source_find(const char *source, const char *sample, char *out, embed_word capacity);

    long engine_source_lanes(const char *source, const char *sample, unsigned long long *lanes, EngineError *error);

    // starts to read the span of the sample of an archive source on a thread of its own. It is the span that the next
    // read of that sample requests. The buffer holds one span at a time, and a request for another lets the last one
    // go. A source that is not an archive, or a sample that it does not hold, is an error and allocates nothing
    long engine_source_prefetch(const char *source, const char *sample, EngineError *error);

    unsigned int engine_source_samples(const char *source, char ***names);

    unsigned int engine_set_samples(const char *set, char ***names);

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

    void engine_view_release(EngineView *view);

#ifdef __cplusplus
}
#endif

#endif
