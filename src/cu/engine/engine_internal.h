// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// What the engine_*.cu pieces share: its includes, types and the functions one piece calls in another
#ifndef ENGINE_INTERNAL_H
#define ENGINE_INTERNAL_H

#include "engine.h"

#include "../../../includes/codecs/blosc/blosc.h"
#include "../../../includes/codecs/deflate/deflate.h"
#include "../../../includes/codecs/inflate/inflate.h"
#include "../../../includes/codecs/lz4/lz4.h"
#include "../../../includes/codecs/snappy/snappy.h"
#include "../../../includes/codecs/zip/zip.h"
#include "../../../includes/codecs/zstd/zstd.h"
#include "../../../includes/file_defs/krep/krep.h"
#include "../../../includes/formats/cfg_json/cfg_json.h"
#include "../../../includes/formats/dicom/dicom.h"
#include "../../../includes/formats/hdf5/hdf5.h"
#include "../../../includes/formats/nifti/nifti.h"
#include "../../../includes/formats/npy/npy.h"
#include "../../../includes/formats/nrrd/nrrd.h"
#include "../../../includes/formats/parquet/parquet.h"
#include "../../../includes/formats/stack/stack.h"
#include "../../../includes/formats/tiff/tiff.h"
#include "../../../includes/formats/zarr/zarr.h"
#include "analysis/compression/compression.h"
#include "analysis/cycle/cycle.h"
#include "analysis/entropy_history/entropy_history.h"
#include "analysis/key_schedule/key_schedule.h"
#include "analysis/keymath/keymath.h"
#include "analysis/residual/residual.h"
#include "analysis/tower/tower.h"
#include "analysis/unit_sweep/unit_sweep.h"
#include "codegen_device.h"
#include "crc.h"
#include "nbody/grow/grow.h"
#include "nbody/max_tree/max_tree.h"
#include "runtime/obsignatio/obsignatio.h"
#include "verba_scribo/verba_linea.h"

#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#else
#include "../../../includes/platform/posix/posix_kernel.h"
#endif

void engine_error_latch(const EngineError *error);

#define ENGINE_CHECK(condition_, evacaddr_, error_, type_)                                                             \
    engine_error_check((condition_), (type_), ENGINE_MODULE_ENGINE, (unsigned int)__LINE__, (const void *)(evacaddr_), \
                       (error_))

// the status of a call of the platform: 0 for success, and 1 for a refusal
#define ENGINE_STATUS_CHECK(call_, evacaddr_, error_)                                                                  \
    engine_status_check((int)(call_), ENGINE_MODULE_ENGINE, (unsigned int)__LINE__, (const void *)(evacaddr_), (error_))

#define ENGINE_IO(condition_, evacaddr_, error_)                                                                       \
    engine_io_check((condition_), ENGINE_MODULE_ENGINE, (unsigned int)__LINE__, (const void *)(evacaddr_), (error_))

#define ENTRY_PATH_CAPACITY ENGINE_PATH_CAPACITY

#define ENTRY_CRYSTAL_SUFFIX ".kcr"

extern "C" long engine_key_encode(const EngineStep *steps, unsigned int count, CycleKey **key, EngineError *error);

struct EngineResidualResident
{
    CycleKey *key;
    unsigned int smooth_orders[ENGINE_AXES];
    unsigned int background_orders[ENGINE_AXES];
    unsigned int comb[ENGINE_AXES];
    unsigned int smooth_spaced[ENGINE_AXES][ENGINE_SPACINGS];
    unsigned int background_spaced[ENGINE_AXES][ENGINE_SPACINGS];
    unsigned short *volume;
    unsigned int *residual;
    unsigned int *check;
    size_t volume_voxels;
    size_t residual_words;
    size_t check_words;
};

struct EngineResidualPlanesResident
{
    unsigned int *planes;
    unsigned int *residual;
    size_t plane_words;
    size_t residual_words;
};

int entry_directories_make(const char *path, int include_last, unsigned int *made);

void entry_directories_remove(const char *path, int include_last, unsigned int made);

extern "C" int engine_directories_make(const char *path, int include_last);

extern "C" int engine_sample_path(char *out, size_t capacity, const char *set, const char *sample, const char *suffix);

const EngineIngestTools *entry_ingest_tools(void);

int entry_exists(const char *path);

int entry_is_file(const char *path);

int entry_joined(char *out, size_t capacity, const char *root, const char *leaf);

struct EntryJson
{
    char *text;
    size_t length;
    CfgJsonToken *tokens;
    unsigned int count;
};

void entry_json_release(EntryJson *json);

int entry_json_load(const char *path, EntryJson *json);

unsigned int entry_json_at(const EntryJson *json, unsigned int object, const char *name);

unsigned int entry_json_element(const EntryJson *json, unsigned int array, unsigned int at);

int entry_json_text(const EntryJson *json, unsigned int token, char *out, size_t capacity);

int entry_json_list(const EntryJson *json, unsigned int array, unsigned long long *values, unsigned int *count,
                    unsigned int capacity);

int entry_element_named(const char *name, EngineArrayExtent *extent, unsigned int *big_endian);

int entry_codec_named(const char *name, EngineCodec *codec);

char entry_axis_named(const char *name);

struct EntryOme
{
    unsigned int rank;
    char axes[ENGINE_ARRAY_RANK];
    char path[256];
};

int entry_ome(const EntryJson *json, unsigned int attributes, EntryOme *ome);

int entry_zarr_describe(const char *root, const char *member, ZarrLayout *layout, char *array_root, size_t capacity);

enum EntrySourceType
{
    ENTRY_SOURCE_NONE = 0,
    ENTRY_SOURCE_ZARR = 1,
    ENTRY_SOURCE_TIFF = 2,
    ENTRY_SOURCE_HDF5 = 3,
    ENTRY_SOURCE_NPY = 4,
    ENTRY_SOURCE_NRRD = 5,
    ENTRY_SOURCE_NIFTI = 6,
    ENTRY_SOURCE_STACK = 7,
    ENTRY_SOURCE_DICOM = 8,
    ENTRY_SOURCE_NO_MEMBER = 9,
    ENTRY_SOURCE_PARQUET = 10
};

struct EntrySource
{
    EntrySourceType type;
    char path[ENTRY_PATH_CAPACITY];
    const char *member;
    ZarrLayout layout;
    EngineArrayExtent extent;
};

int entry_ends(const char *path, const char *suffix);

extern "C" long engine_source_read(const EngineSourceRequest *request, unsigned long long extent[4],
                                   unsigned short **volume);

#define ENTRY_SOURCE_SUFFIX_COUNT 18u

extern const char *const ENTRY_SOURCE_SUFFIXES[ENTRY_SOURCE_SUFFIX_COUNT];

extern "C" int engine_source_find(const char *source, const char *sample, char *out, size_t capacity);

unsigned long long entry_lanes(const unsigned long long extent[4]);

// The bridge from a crystal to its parent (engine_source.cu), the reverse of engine_source_read. The shape gives the
// parent's axes in their own order with their sizes. The array `placed` names the parent's axis of each of t z y x,
// -1 where it has none. 1, or 0 with the error set
int entry_parent_shape(const EngineStream *stream, unsigned int *rank, unsigned long long sizes[ENGINE_ARRAY_RANK],
                       char axes[ENGINE_ARRAY_RANK], int placed[4], EngineError *error);

int entry_parent_elements(const unsigned short *lanes, const EngineStream *stream, unsigned char *out,
                          unsigned long long capacity, EngineError *error);

int entry_parent_bridged(const EngineParent *parent);

// a member of the parent written again, with its name not ended by a zero. 1 goes on to the next member. 0 stops with
// the error that the callee set
typedef int (*EntryMemberEach)(void *context, const char *name, unsigned long long name_length,
                               const unsigned char *bytes, unsigned long long count);

// `count` is the parent's elements, one channel of them
int entry_parent_members(const EngineParent *parent, const EngineSideBytes *side, const unsigned char *elements,
                         unsigned long long count, EntryMemberEach each, void *context, EngineError *error);

// 1 where the program reaches a device. A host with none lifts, lowers and seals on the host (engine_listing.cu)
int entry_on_device(void);

// Joins the reader of each span that an archive reads ahead, and gives back the spans' bytes
void entry_spans_released(void);

// The stream decoded and lowered in one job of the device. The rebuilt samples cross out into `rebuilt`, a room of the
// lanes of the extent. The count of the samples that differ from `lanes` goes in `*mismatches`, 0 where `lanes` is
// NULL. 1, or 0 with the error set
int entry_iapx_decode(const EngineStream *stream, const unsigned short *lanes, unsigned short *rebuilt,
                      unsigned long long *mismatches, EngineError *error);

// The samples `lanes` on the host lifted and encoded in one job of the device, the code in `stream`. 1, or 0 with the
// error set
int entry_iapx_encode(const unsigned short *lanes, const unsigned long long extent[4], EngineStream *stream,
                      unsigned int *floors, EngineError *error);

int entry_side_pack(EngineSideSection *section, EngineError *error);

int entry_side_same(const EngineSideBytes *one, const EngineSideBytes *other);

static_assert(OBSIGNATIO_SIGNUM_BYTES == ENGINE_SIGNUM_BYTES, "the engine's signum is obsignatio's");

int entry_signum_same(const EngineSignum *one, const EngineSignum *other);

// The seal of a crystal. It holds the nodes of the samples `lanes` on the host and the leaves of the chunks of the
// stream. It also holds the roots of the stream, the side and the sample
int entry_seal_make(const unsigned short *lanes, const EngineStream *stream, const EngineSideSection *section,
                    EngineSeal *seal, EngineError *error);

// The crystal read back and checked against its seal. The samples `source` on the host, where not NULL, count the
// samples that differ. The rebuilt samples go in `rebuilt`, where not NULL, and else in a room that the call takes and
// gives back
int entry_crystal_verify(const EngineStream *file, EngineSideSection *section, const EngineSeal *seal,
                         const unsigned short *source, unsigned short *rebuilt, EngineSampleRecord *record,
                         EngineError *error);

int entry_set_root(const EngineSignum *roots, unsigned long long count, EngineSignum *root, EngineError *error);

#define ENTRY_ROW_TEXT 640u

void entry_signum_text(VerbaLinea *line, const EngineSignum *signum);

void entry_percent(VerbaLinea *line, unsigned long long part, unsigned long long total);

unsigned long long entry_report_capacity(char *const *samples, unsigned long long reached, const char *source,
                                         const char *set);

void entry_report_total(VerbaLinea *line, const EngineSetReport *report, unsigned int count);

void entry_seal_failure(VerbaLinea *line, const EngineSampleRecord *record);

extern "C" long engine_iapx_load(const char *set, const char *sample, unsigned long long extent[4],
                                 unsigned short **volume, EngineSignum *root, EngineSideBytes *side,
                                 EngineError *error);

#endif
