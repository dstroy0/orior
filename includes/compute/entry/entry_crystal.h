// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// entry_crystal.h: what the crystal's bridges share. They read a source and its side bytes, code and seal the
// crystal, and bridge it back to the parent. The bridges are C. A C program such as arto links them with no part of
// the device, and the engine links the same objects. The header includes no header of C++, and every call here has C
// linkage
#ifndef ENTRY_CRYSTAL_H
#define ENTRY_CRYSTAL_H

#include "entry.h"

#include "../../codecs/blosc/blosc.h"
#include "../../codecs/crc/crc.h"
#include "../../codecs/inflate/inflate.h"
#include "../../codecs/kcr/compression.h"
#include "../../codecs/lz4/lz4.h"
#include "../../codecs/obsignatio/obsignatio.h"
#include "../../codecs/snappy/snappy.h"
#include "../../codecs/tower/tower_device.h"
#include "../../codecs/zip/zip.h"
#include "../../codecs/zstd/zstd.h"
#include "../../file_defs/krep/krep.h"
#include "../../formats/cfg_json/cfg_json.h"
#include "../../formats/dicom/dicom.h"
#include "../../formats/fits/fits.h"
#include "../../formats/hdf5/hdf5.h"
#include "../../formats/nifti/nifti.h"
#include "../../formats/npy/npy.h"
#include "../../formats/nrrd/nrrd.h"
#include "../../formats/parquet/parquet.h"
#include "../../formats/stack/stack.h"
#include "../../formats/tiff/tiff.h"
#include "../../formats/zarr/zarr.h"
#include "verba_scribo/verba_linea.h"

#ifdef __cplusplus
extern "C"
{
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

    int entry_directories_make(const char *path, int include_last, unsigned int *made);

    void entry_directories_remove(const char *path, int include_last, unsigned int made);

    int engine_directories_make(const char *path, int include_last);

    int engine_sample_path(char *out, embed_word capacity, const char *set, const char *sample, const char *suffix);

    const EngineIngestTools *entry_ingest_tools(void);

    int entry_exists(const char *path);

    int entry_is_file(const char *path);

    int entry_joined(char *out, embed_word capacity, const char *root, const char *leaf);

    typedef struct EntryJson
    {
        char *text;
        embed_word length;
        CfgJsonToken *tokens;
        unsigned int count;
    } EntryJson;

    void entry_json_release(EntryJson *json);

    int entry_json_load(const char *path, EntryJson *json);

    unsigned int entry_json_at(const EntryJson *json, unsigned int object, const char *name);

    unsigned int entry_json_element(const EntryJson *json, unsigned int array, unsigned int at);

    int entry_json_text(const EntryJson *json, unsigned int token, char *out, embed_word capacity);

    int entry_json_list(const EntryJson *json, unsigned int array, unsigned long long *values, unsigned int *count,
                        unsigned int capacity);

    int entry_element_named(const char *name, EngineArrayExtent *extent, unsigned int *big_endian);

    int entry_codec_named(const char *name, EngineCodec *codec);

    char entry_axis_named(const char *name);

    typedef struct EntryOme
    {
        unsigned int rank;
        char axes[ENGINE_ARRAY_RANK];
        char path[256];
    } EntryOme;

    int entry_ome(const EntryJson *json, unsigned int attributes, EntryOme *ome);

    int entry_zarr_describe(const char *root, const char *member, ZarrLayout *layout, char *array_root,
                            embed_word capacity);

    // The arrays of a zarr store that its shard holds, with the cells of their layouts and paths. `images` counts the
    // images of every array, a crystal each. `count` is 0 where the store has no shard
    typedef struct
    {
        unsigned int count;
        unsigned long long images;
        ZarrShardArray *arrays;
        ZarrLayout *layouts;
        char *paths;
    } EntryZarrStore;

    // The arrays of the zarr store at `root`, found by the zarr.json of each node. `axes`, where not EMBED_NULL, names
    // the axes of every array, as the source read takes them. The count is 0 where an array has chunks that no shard
    // codes again (zarr_shard.c). 1, or 0 with the error set. The caller gives the cells back by
    // entry_zarr_store_release
    int entry_zarr_store(const char *root, const char *axes, EntryZarrStore *store, EngineError *error);

    void entry_zarr_store_release(EntryZarrStore *store);

    typedef enum EntrySourceType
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
        ENTRY_SOURCE_PARQUET = 10,
        ENTRY_SOURCE_FITS = 11
    } EntrySourceType;

    typedef struct EntrySource
    {
        EntrySourceType type;
        char path[ENTRY_PATH_CAPACITY];
        const char *member;
        ZarrLayout layout;
        EngineArrayExtent extent;
    } EntrySource;

    int entry_ends(const char *path, const char *suffix);

    // the format (KrepParent) the ingest reads the file at `path` as, by its bytes or its name, and 0 where it
    // reads none
    unsigned int entry_parent_format(const char *path);

    long engine_source_read(const EngineSourceRequest *request, unsigned long long extent[4], unsigned short **volume);

#define ENTRY_SOURCE_SUFFIX_COUNT 21u

    static const char *const ENTRY_SOURCE_SUFFIXES[ENTRY_SOURCE_SUFFIX_COUNT] = {
        ".ome.zarr", ".zarr", ".n5",   ".ome.tiff", ".ome.tif", ".tiff", ".tif",   ".hdf5", ".h5",  ".ims", ".npz",
        ".npy",      ".nhdr", ".nrrd", ".nii.gz",   ".nii",     ".hdr",  ".stack", ".fits", ".fit", ".fts"};

    int engine_source_find(const char *source, const char *sample, char *out, embed_word capacity);

    unsigned long long entry_lanes(const unsigned long long extent[4]);

    // The bridge from a crystal to its parent (entry_source.c), the reverse of engine_source_read. The shape gives
    // the parent's axes in their own order with their sizes. The array `placed` names the parent's axis of each of
    // t z y x, -1 where it has none. 1, or 0 with the error set
    int entry_parent_shape(const EngineStream *stream, unsigned int *rank, unsigned long long sizes[ENGINE_ARRAY_RANK],
                           char axes[ENGINE_ARRAY_RANK], int placed[4], EngineError *error);

    int entry_parent_elements(const unsigned short *lanes, const EngineStream *stream, unsigned char *out,
                              unsigned long long capacity, EngineError *error);

    // The parent's elements, `count` bytes of them, taken into the lanes of the stream's extent as engine_source_read
    // takes a source's: the reverse of entry_parent_elements. A tile of a grid comes into its lanes this way, read from
    // the file by its rows. 1, or 0 with the error set
    int entry_parent_lanes(const unsigned char *elements, unsigned long long count, const EngineStream *stream,
                           unsigned short *lanes, EngineError *error);

    // the planes of 16-bit words that one element of the parent takes in the lanes, by its element word (kcr.h)
    unsigned int entry_parent_planes(unsigned long long element);

    int entry_parent_bridged(const EngineParent *parent, const EngineSideBytes *side);

    // a member of the parent written again, with its name not ended by a zero. 1 goes on to the next member. 0 stops
    // with the error that the callee set
    typedef int (*EntryMemberEach)(void *context, const char *name, unsigned long long name_length,
                                   const unsigned char *bytes, unsigned long long count);

    // `count` is the parent's elements, one channel of them
    int entry_parent_members(const EngineParent *parent, const EngineSideBytes *side, const unsigned char *elements,
                             unsigned long long count, EntryMemberEach each, void *context, EngineError *error);

    // The run asked to stop. A handler of an interrupt can call it, as it only stores one atomic word
    void entry_stop_ask(void);

    // 1 once entry_stop_ask ran
    int entry_stop_asked(void);

    // 1 where the run goes on, or 0 with the error set once the program asked it to stop. Each lift and each lower
    // starts with it, and each tile of a grid has one of them. The run then ends as after any error, and each cell and
    // each launch ends in its order
    int entry_going(EngineError *error);

    // 1 where the program reaches a device. A host with none lifts, lowers and seals on the host. A program with no
    // part of the device links a version that gives 0
    int entry_on_device(void);

    // The job that codes a plane's large floors on the device, or 0 where the program has no device. The coder then
    // codes them on the host's threads (compression.h)
    CompressionFloorsJob entry_compression_floors(void);

    // The slots of the device that hold the large floors of many crystals for one launch, or EMBED_NULL where the
    // program has no device (compression.h)
    const CompressionFloorsSlots *entry_compression_slots(void);

    // The bytes of the device that a lift or a lower takes at most for each lane
#define ENTRY_DEVICE_LANE_BYTES 12ULL

    // 1 where the persistent tier of the pool of the device can still give `bytes`, else 0. A program with no device
    // gives 0
    int entry_device_room(unsigned long long bytes);

    // The memory budget of a program's crystals from the `memory` bytes that it names, 0 where it names none. A
    // program that reaches a device declares the pool of the device at the budget, before the first job. The device
    // gives no page only when the program touches it. Thus a program that names no budget takes the default pool of
    // the device as its budget. A named budget loses the bytes of the device's staging region, which the host pool
    // holds. A program with no part of the device gives `memory` back
    unsigned long long entry_memory_budget(unsigned long long memory);

    // The phases of the work on a crystal, each timed apart. No phase holds another. The phases are the side pass of a
    // grid, the read of the source, the lift and the code. The flat form, the byte form and the seal follow. Then the
    // decode, the lower and the write back.
    //
    // The flat form and the byte form are the codes of the other forms (kcr.h). The ranks phase is a wide element's
    // keys, their sort, each rank and the table, both ways (kcr.h). The lift and the code of the ranks and the table
    // count in their own phases
    typedef enum
    {
        ENTRY_PHASE_SIDE = 0,
        ENTRY_PHASE_READ,
        ENTRY_PHASE_LIFT,
        ENTRY_PHASE_CODE,
        ENTRY_PHASE_FLAT,
        ENTRY_PHASE_BYTES,
        ENTRY_PHASE_SEAL,
        ENTRY_PHASE_DECODE,
        ENTRY_PHASE_LOWER,
        ENTRY_PHASE_WRITE_BACK,
        ENTRY_PHASE_RANKS,
        ENTRY_PHASE_COUNT
    } EntryPhase;

    // The nanoseconds from `begun` (platform_clock_ns) to now added to the phase. Workers can add at the same time
    void entry_phase_timed(EntryPhase phase, unsigned long long begun);

    // the nanoseconds of the phase since the program started
    unsigned long long entry_phase_nanoseconds(EntryPhase phase);

    // the name of the phase, a text of the program
    const char *entry_phase_name(EntryPhase phase);

    // Joins the reader of each span that an archive reads ahead, and gives back the spans' bytes
    void entry_spans_released(void);

    // The stream decoded and lowered in one job of the device. The rebuilt samples cross out into `rebuilt`, a room of
    // the lanes of the extent. The count of the samples that differ from `lanes` goes in `*mismatches`, 0 where `lanes`
    // is EMBED_NULL. 1, or 0 with the error set
    int entry_iapx_decode(const EngineStream *stream, const unsigned short *lanes, unsigned short *rebuilt,
                          unsigned long long *mismatches, EngineError *error);

    // The samples `lanes` on the host lifted and encoded in one job of the device, the code in `stream`. `planes` is
    // entry_parent_planes of the parent's element, each plane a tower of its own. The stream's offsets and words lie
    // in `cells`, the caller's, until its next encode into them. With EMBED_NULL `cells` the encode counts the bytes of
    // its code alone, on the host. `stream` then takes the bits and no words. 1, or 0 with the error set
    int entry_iapx_encode(const unsigned short *lanes, const unsigned long long extent[4], unsigned int planes,
                          CompressionCells *cells, EngineStream *stream, unsigned int *floors, EngineError *error);

    // The sorted distinct keys of a wide element (kcr.h's ranks) and their count. The keys are EMBED_NULL where the
    // count passes KREP_RANKS_MOST
    typedef struct
    {
        unsigned long long *keys;
        unsigned long long count;
    } EntryRankKeys;

    // The keys of the lanes of a wide `element` of 4 or 8 bytes, in a cell of the caller's that
    // entry_ranks_released gives back. 1, or 0 with the error set
    int entry_ranks_keyed(const unsigned short *lanes, const unsigned long long extent[4], unsigned long long element,
                          EntryRankKeys *keys, EngineError *error);
    void entry_ranks_released(EntryRankKeys *keys);

    // the lanes that a stream of ranks of `distinct` values codes and decodes: the ranks and the table's square
    unsigned long long entry_ranks_lanes(const unsigned long long extent[4], unsigned long long element,
                                         unsigned long long distinct);

    // The lanes of a wide `element` as kcr.h's ranks: the rank of each among `keys`, then their table. The stream
    // lies in `cells`, the caller's, and its ranks word counts the keys. 1, or 0 with the error set
    int entry_ranks_encode(const unsigned short *lanes, const unsigned long long extent[4], unsigned long long element,
                           const EntryRankKeys *keys, CompressionCells *cells, EngineStream *stream,
                           unsigned int *floors, EngineError *error);

    // The forms that a crystal's stream may take: the lanes' words, and the ranks of a wide element (kcr.h). The words
    // are the form of every element. A set without them still takes them where no form of the set holds.
    //
    // The words take the tower's code, or one of kcr.h's other forms: the flat code, the byte coder or the raw bytes.
    // ENTRY_FORMS_OF_WORDS holds the four
    typedef enum
    {
        ENTRY_FORM_WORDS = 1,
        ENTRY_FORM_RANKS = 2,
        ENTRY_FORM_FLAT = 4,
        ENTRY_FORM_BYTES = 8,
        ENTRY_FORM_RAW = 16,
        ENTRY_FORMS_OF_WORDS = 29,
        ENTRY_FORMS_ALL = 31
    } EntryForm;

    // What the coder favors among the forms it may take. The size codes each form and keeps the least. The encode and
    // the decode each code one form, the one whose coder runs over the fewest lanes. A rule of counts picks it, and no
    // clock does. A crystal thus comes out the same on each run.
    //
    // Under the encode and the decode, the words keep the tower's code. The other forms of the words code only where
    // the set names no tower. They then code as under the size, and the least of them stays
    typedef enum
    {
        ENTRY_GOAL_SIZE = 0,
        ENTRY_GOAL_ENCODE = 1,
        ENTRY_GOAL_DECODE = 2
    } EntryGoal;

    // A caller's preference: a goal and a set of forms. All 0 is the size over every form
    typedef struct
    {
        unsigned int goal;
        unsigned int forms;
    } EntryPrefer;

    // The encode of entry_iapx_encode in its parts, as a batch of crystals runs it. The lift takes the samples `lanes`
    // into `coefficients`, a cell of the caller of the lanes of the extent. The begin of the code waits in the slots
    // of the device, and the caller may then give the coefficients back. A code that cannot wait codes at once, and
    // `pending` then holds nothing. The end takes the stream after the launch of the slots, and releases `pending`.
    // Each is 1, or 0 with the error set
    int entry_iapx_lifted(const unsigned short *lanes, const unsigned long long extent[4], unsigned int planes,
                          int *coefficients, unsigned int *floors, EngineError *error);
    int entry_iapx_code_begun(int *coefficients, const unsigned long long extent[4], unsigned int planes,
                              CompressionCells *cells, EngineStream *stream, CompressionPending *pending,
                              EngineError *error);
    int entry_iapx_code_ended(const unsigned long long extent[4], unsigned int planes, CompressionCells *cells,
                              EngineStream *stream, CompressionPending *pending, EngineError *error);

    // The byte form of the words of a stream, coded ahead on the workers of a ring (compression_bytes_begun). `length`
    // is the bytes of the form at `code`
    typedef struct
    {
        const unsigned char *code;
        unsigned long long length;
    } EntryBytesAhead;

    // The least form of the words of `lanes` among `forms` (EntryForm). The tower's encode already put them in `stream`
    // and `cells`. The flat form codes the lanes in kcr, the byte form codes their bytes, and the raw form holds them.
    // A form with fewer bytes than the stream and the head's basis word puts its stream in `cells`. It names itself in
    // the basis word. Where `forms` holds no ENTRY_FORM_WORDS, the first form coded takes the tower's place at any
    // size.
    //
    // A crystal of a rule keeps the tower form, and a crystal of ranks keeps its own. `kept` takes the form that stays.
    // The caller sets the parent and the basis first, and seals after. 1, or 0 with the error set
    //
    // `ahead`, where not EMBED_NULL, holds the byte form that the caller coded ahead (compression_bytes_begun), and
    // this call codes no byte form of its own. With EMBED_NULL `cells` each form counts its bytes alone, and `stream`
    // takes the bits and the form of the least, with no words
    int entry_iapx_formed(const unsigned short *lanes, unsigned int planes, unsigned int forms,
                          const EntryBytesAhead *ahead, CompressionCells *cells, EngineStream *stream,
                          unsigned int *kept, EngineError *error);

    // The decode of entry_iapx_decode in its parts. The begin waits in the slots of the device, or holds nothing where
    // the decode cannot wait. The end after the launch of the slots takes the coefficients, or decodes them at once
    // where `pending` holds nothing. It then lowers them as entry_iapx_decode does, and releases `pending`. Each is 1,
    // or 0 with the error set
    int entry_iapx_decode_begun(const EngineStream *stream, CompressionPending *pending, EngineError *error);
    int entry_iapx_decode_ended(const EngineStream *stream, CompressionPending *pending, const unsigned short *lanes,
                                unsigned short *rebuilt, unsigned long long *mismatches, EngineError *error);

    int entry_side_same(const EngineSideBytes *one, const EngineSideBytes *other);

    EMBED_STATIC_ASSERT(OBSIGNATIO_SIGNUM_BYTES == ENGINE_SIGNUM_BYTES, "the engine's signum is obsignatio's");

    int entry_signum_same(const EngineSignum *one, const EngineSignum *other);

    // The seal of a crystal. It holds the nodes of the samples `lanes` on the host and the leaves of the chunks of the
    // stream. It also holds the roots of the stream, of the construction set's side bytes and members in `side`, and
    // of the sample. `side` holds as many members as the stream's leaves word
    // The side root and the members root of `seal`, computed from the construction set `side`. A crystal in a shard
    // holds neither, and its reader takes them here before it checks the sample root
    int entry_seal_shared(const EngineSideBytes *side, EngineSeal *seal, EngineError *error);

    int entry_seal_make(const unsigned short *lanes, const EngineStream *stream, const EngineSideBytes *side,
                        EngineSeal *seal, EngineError *error);

    // The crystal read back and checked against its seal. The seal's roots of the construction set check `side`,
    // where not EMBED_NULL. The samples `source` on the host, where not EMBED_NULL, count the samples that differ.
    // The rebuilt samples go in `rebuilt`, where not EMBED_NULL, and else in a room that the call takes and gives back
    int entry_crystal_verify(const EngineStream *file, const EngineSideBytes *side, const EngineSeal *seal,
                             const unsigned short *source, unsigned short *rebuilt, EngineSampleRecord *record,
                             EngineError *error);

    // The check of entry_crystal_verify in two parts, with the decode between them. The open checks the stream's
    // roots and those of the construction set, and `fresh` takes the seal that the check builds. The close checks the
    // rebuilt `samples` against the seal and gives `fresh` back. An open that fails holds no fresh seal. Each is 1, or
    // 0 with the error set
    int entry_crystal_opened(const EngineStream *file, const EngineSideBytes *side, const EngineSeal *seal,
                             EngineSeal *fresh, EngineSampleRecord *record, EngineError *error);
    int entry_crystal_closed(const EngineStream *file, const EngineSeal *seal, EngineSeal *fresh,
                             const unsigned short *samples, EngineSampleRecord *record, EngineError *error);

    int entry_set_root(const EngineSignum *roots, unsigned long long count, EngineSignum *root, EngineError *error);

#define ENTRY_ROW_TEXT 640u

    void entry_signum_text(VerbaLinea *line, const EngineSignum *signum);

    void entry_percent(VerbaLinea *line, unsigned long long part, unsigned long long total);

    unsigned long long entry_report_capacity(char *const *samples, unsigned long long reached, const char *source,
                                             const char *set);

    void entry_report_total(VerbaLinea *line, const EngineSetReport *report, unsigned int count);

    void entry_seal_failure(VerbaLinea *line, const EngineSampleRecord *record);

    // One source ingested into the crystal at `crystal`. The call reads, codes, seals and writes the source. It then
    // reads the crystal back, rebuilds it against the source, and writes its parent again where the parent has a
    // bridge. `member` names the sample inside an archive, and is EMBED_NULL for a source of its own. The crystal's
    // folder is the caller's to make and to remove.
    //
    // `lanes_most` is the most lanes one crystal of a shard may hold, 0 for no bound. An image of more goes into a grid
    // of tiles, each a crystal under it. `prefer` is what the coder favors among the forms. A caller that leaves it 0
    // takes the least bytes over every form
    typedef struct
    {
        const char *source;
        const char *member;
        const char *axes;
        unsigned int channel;
        const char *crystal;
        EngineSampleRecord *record;
        EngineError *error;
        unsigned long long lanes_most;
        EntryPrefer prefer;
    } EntryCrystalIngest;

    // The bytes one lane of a crystal takes at most while the crystal codes and checks. The source's lanes take 2 and
    // the rebuilt lanes 2. The coefficients take 4. The coder's first room for its stream takes 2, the stream it keeps
    // 2, and the copy that the read back parses 2. The tile's elements as the file gives them take 2. A memory budget
    // over this is the most lanes a crystal may hold
#define ENTRY_TILE_LANE_BYTES 16ULL

    // 1 where the crystal stays: sealed, read back whole and rebuilt to the source. A parent with members writes its
    // construction set beside the crystal (kcs.h). On 0 the call removes both files
    int entry_crystal_ingest(const EntryCrystalIngest *ingest);

    // The crystal at `crystal` read, checked against its seal and rebuilt to its lanes. `head` takes its head words
    // with no stream. `side`, where not EMBED_NULL, takes the members and side bytes of the construction set beside the
    // crystal, which the seal checks too. The caller gives them back by engine_side_release
    int entry_crystal_loaded(const char *crystal, EngineStream *head, unsigned short **volume, EngineSignum *root,
                             EngineSideBytes *side, EngineSampleRecord *record, EngineError *error);

    // The crystal at `crystal` opened as its parent's elements. `loaded` says whether the crystal itself loaded, so
    // that a caller tells a crystal that failed its seal from a parent with no shape
    int entry_view_opened(const char *crystal, EngineView *view, EngineSampleRecord *record, int *loaded,
                          EngineError *error);

    // The word of the bridge as it writes: `count` bytes of file `file` from `at` are on the disk. The files count in
    // the order that entry_parent_listed gives them. 1 goes on, and 0 stops the bridge with the error that the callee
    // set. A mount serves each byte from the disk once the bridge gave its word for it
    typedef int (*EntryFilePlaced)(void *context, unsigned long long file, unsigned long long at,
                                   unsigned long long count);

    typedef struct
    {
        EntryFilePlaced placed;
        void *context;
    } EntryFileHeard;

    // one file that the bridge writes: its path under the folder, not ended by a zero, and its bytes
    typedef int (*EntryParentFile)(void *context, const char *name, unsigned long long name_length,
                                   unsigned long long bytes);

    // The files that the bridge writes from the crystal or shard at `crystal`, in their order, each handed to `each`.
    // The call reads the crystal's head and the construction set alone, and decodes no crystal. The bridge checks the
    // seal as it writes. 1, or 0 with the error set, also where the parent's format has no bridge
    int entry_parent_listed(const char *crystal, EntryParentFile each, void *context, EngineError *error);

    // The parent's members of an open view written under `folder`, each name kept inside it. `heard`, where not
    // EMBED_NULL, takes the word of each member once its file is whole
    int entry_parent_filed(const EngineView *view, const char *folder, const EntryFileHeard *heard, EngineError *error);

#define ENTRY_SHARD_SUFFIX ".ksh"

    // The count of image units at `source`, into `count`. A shard keeps a crystal of each image. An image whose lanes
    // pass a `lanes_most` not 0 has a crystal for each tile, and then `tiled` takes 1. A TIFF array counts 1 only
    // where it goes as a grid. `axes`, where not EMBED_NULL, is the axes word of -a, and it names the axes of a TIFF
    // grid.
    //
    // The count is 0 where no shard holds the source. A source of two or more, or of a tiled image, goes into a shard
    // (ksh.h). 1, or 0 with the error set
    int entry_shard_images(const char *source, const char *axes, unsigned long long lanes_most,
                           unsigned long long *count, int *tiled, EngineError *error);

    // 1 where the file at `path` is a shard of crystals, by its type and format and not by its name
    int entry_is_shard(const char *path);

    // One source of many images ingested into the shard at `ingest->crystal`: a crystal for each image, sealed against
    // the one construction set that follows them. The call reads each crystal back and rebuilds it against its image
    // before the next. It writes the parent again from them all and checks it, then reads the shard back from its
    // file. On 0 the call removes the shard
    int entry_shard_ingest(const EntryCrystalIngest *ingest);

    // One tile of a grid as entry_tiles_each reads it: the tile's place, the count of tiles, and its head. `lanes`
    // holds its lanes in a temporary cell that the call gives back after the return. `lanes` is EMBED_NULL for a tile
    // of one value throughout, which a shard keeps in its construction set alone. 1 goes on to the next tile, and 0
    // stops the read
    typedef int (*EntryTileRead)(void *context, unsigned long long tile, unsigned long long tiles,
                                 const EngineStream *head, unsigned short *lanes);

    // Each tile of the grid that the ingest of `ingest->source` cuts under `ingest->lanes_most`, read in turn into
    // `each`. Only one tile's lanes take memory at a time. The source is a TIFF array or one FITS image that goes as a
    // grid. The call writes no file. 1, or 0 with the error set where the read or `each` fails
    int entry_tiles_each(const EntryCrystalIngest *ingest, EntryTileRead each, void *context);

    // The shard at `shard` read, each crystal checked against its seal and rebuilt, and the parent written again and
    // checked against its CRC-32 and bytes. Where `folder` is not EMBED_NULL the parent goes there by its name.
    // `heard`, where not EMBED_NULL, takes the word of each piece as it reaches the file. On a device, the tiles of a
    // grid load in batches under `lanes_most`, the budget in lanes at ENTRY_TILE_LANE_BYTES each. The record's root is
    // the root of the crystals' roots. 1, or 0 with the error set
    int entry_shard_filed(const char *shard, const char *folder, const EntryFileHeard *heard,
                          unsigned long long lanes_most, EngineSampleRecord *record, EngineError *error);

#ifdef __cplusplus
}
#endif

#endif
