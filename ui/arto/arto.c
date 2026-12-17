// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// arto.c: the compressor of a source into its crystal, on the host. It links the engine's crystal pieces, which are C,
// and runs the bodies the engine runs: the same read, code, seal, read back and bridge. It links no C library.
//
// `arto [-f] [-o <out.kcr>] [-m <member>] [-a <axes>] [-n <channel>] [-M <bytes>] <source>` compresses a source, a
// file or a folder that is one store, such as a zarr.
// `arto -d [-o <folder>] <in.kcr>` writes its parent again. `arto -t <in.kcr>...` checks each crystal, and
// `arto -l <in.kcr>...` reads each crystal's head. The flag -p with any run gives the time of each phase after it.
// A FITS source of two or more images goes into a shard, <out.ksh>, a crystal for each image and the construction set
// they share.
//
// The flag -M is the memory arto works in. The platform places a pool of that many bytes, and the pool refuses a take
// past it. A FITS image whose crystal does not fit it goes into a shard as a grid of square tiles. A tile that is not
// one value throughout has a crystal.
//
// A build that links the device (build_arto_device.sh) keeps the device's staging region in the host pool. Its tiles
// thus fit -M less that region, and the pool of the device takes the same bytes. Where -M names none, the default
// pool of the device is the budget, and a large image there goes into tiles too. A decode or a check on the device
// takes the -M of the compress. The lower of a crystal takes its lanes on the device.
// Each call above takes a .ksh where it takes a .kcr
#include "../../includes/platform/platform.h"
#include "../../src/cu/engine/engine_crystal.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// The pool where no -M names one. A crystal holds a whole sample in memory while it codes, and the pool takes its
// pages only as the program touches them
const unsigned long long g_program_pool_bytes = 1ULL << 33;

#define ARTO_LINE_BYTES 4096u

#define ARTO_COMPRESS 0u
#define ARTO_DECOMPRESS 1u
#define ARTO_TEST 2u
#define ARTO_LIST 3u

typedef struct
{
    unsigned int mode;
    int force;
    // 1 where -p asks for the time of each phase after the run
    int phases;
    const char *out;
    const char *member;
    const char *axes;
    unsigned int channel;
    unsigned long long memory;
    int first_path;
    int argc;
    char **argv;
} ArtoArgs;

static unsigned long long arto_length(const char *text)
{
    return EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR);
}

static int arto_same(const char *left, const char *right)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = left, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = right,
                      .ci = EMBED_FALSE) != 0;
}

static void arto_say(int errors, VerbaLinea *line)
{
    if (mmgr_line_ok(line))
    {
        const size_t length = mmgr_line_finish(line);
        platform_terminal_write(errors, line->out, length);
    }
}

static void arto_text(int errors, const char *text)
{
    platform_terminal_write(errors, text, arto_length(text));
}

static void arto_usage(void)
{
    arto_text(1, "use: arto [-f] [-o <out.kcr>] [-m <member>] [-a <axes>] [-n <channel>] [-M <bytes>] <source>\n"
                 "     a source is a file, or a folder that is one store, such as a zarr\n"
                 "     arto -d [-o <folder>] <in.kcr>\n"
                 "     arto -t <in.kcr>...\n"
                 "     arto -l <in.kcr>...\n"
                 "     a FITS source of many images gives <source>.ksh, a shard, and -d, -t and -l take it\n"
                 "     -M is the bytes of arto's memory; a FITS image whose crystal passes it goes into a shard as\n"
                 "     tiles\n"
                 "     -p with any run gives the milliseconds of each phase of the work after it\n");
}

// The failure of one path: the path, what failed, and the engine's error, its type, its part, its site and the status
// the system gave
static void arto_failed(const char *path, const char *what, const EngineError *error)
{
    char text[ARTO_LINE_BYTES];
    VerbaLinea line = mmgr_line_over(text, sizeof(text));
    mmgr_line_put(&line, "arto: ");
    mmgr_line_put(&line, path);
    mmgr_line_put(&line, ": ");
    mmgr_line_put(&line, what);
    // a refusal of arto's own, before any engine call, latched no error and has none to give
    if (error->type == ENGINE_ERROR_NONE)
    {
        mmgr_line_ch(&line, '\n');
        arto_say(1, &line);
        return;
    }
    mmgr_line_put(&line, " (error type ");
    mmgr_line_decimal(&line, (unsigned long long)error->type, 1u);
    mmgr_line_put(&line, ", part ");
    mmgr_line_decimal(&line, (unsigned long long)error->module, 1u);
    mmgr_line_put(&line, ", site ");
    mmgr_line_decimal(&line, (unsigned long long)error->site, 1u);
    mmgr_line_put(&line, ", status ");
    mmgr_line_decimal_signed(&line, (long long)error->status);
    mmgr_line_put(&line, ")\n");
    arto_say(1, &line);
}

// the words parsed. 0 where they name no run arto has
static int arto_parsed(int argc, char **argv, ArtoArgs *args)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args, .bytes = sizeof(*args), .val = 0);
    args->argc = argc;
    args->argv = argv;
    int at = 1;
    while ((at < argc) && (argv[at][0] == '-') && (argv[at][1] != '\0'))
    {
        const char *const word = argv[at];
        const int valued = arto_same(word, "-o") || arto_same(word, "-m") || arto_same(word, "-a") ||
                           arto_same(word, "-n") || arto_same(word, "-M");
        if (valued && ((at + 1) >= argc))
        {
            return 0;
        }
        if (arto_same(word, "-d"))
        {
            args->mode = ARTO_DECOMPRESS;
        }
        else if (arto_same(word, "-t"))
        {
            args->mode = ARTO_TEST;
        }
        else if (arto_same(word, "-l"))
        {
            args->mode = ARTO_LIST;
        }
        else if (arto_same(word, "-f"))
        {
            args->force = 1;
        }
        else if (arto_same(word, "-p"))
        {
            args->phases = 1;
        }
        else if (arto_same(word, "-o"))
        {
            args->out = argv[at + 1];
        }
        else if (arto_same(word, "-m"))
        {
            args->member = argv[at + 1];
        }
        else if (arto_same(word, "-a"))
        {
            args->axes = argv[at + 1];
        }
        else if (arto_same(word, "-n"))
        {
            const char *end = NULL;
            const unsigned long long channel =
                EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = argv[at + 1], .end = &end, .base = 10);
            if ((end == NULL) || (*end != '\0') || (end == argv[at + 1]) || (channel > 0xFFFFFFFFULL))
            {
                return 0;
            }
            args->channel = (unsigned int)channel;
        }
        else if (arto_same(word, "-M"))
        {
            const char *end = NULL;
            const unsigned long long memory =
                EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = argv[at + 1], .end = &end, .base = 10);
            // a budget under one lane's working bytes holds no crystal at all
            if ((end == NULL) || (*end != '\0') || (end == argv[at + 1]) || (memory < ENTRY_TILE_LANE_BYTES))
            {
                return 0;
            }
            args->memory = memory;
        }
        else
        {
            return 0;
        }
        at += valued ? 2 : 1;
    }
    args->first_path = at;
    const int paths = argc - at;
    // a compress and a decompress take one path, since -o names one output
    return (paths >= 1) && ((args->mode == ARTO_TEST) || (args->mode == ARTO_LIST) || (paths == 1));
}

// The pool of the run: the bytes that -M names, as the window's pool is the budget its setting names. The words
// parse before the pool is there, and the parse takes no cell. Words that do not parse leave the default, and
// program_main then refuses them
unsigned long long program_pool_bytes(int count, char **words)
{
    ArtoArgs args;
    return (arto_parsed(count, words, &args) && (args.memory != 0ULL)) ? args.memory : g_program_pool_bytes;
}

// `path` with `suffix` after it, into `out`. 0 where it does not fit
static int arto_suffixed(char *out, size_t capacity, const char *path, const char *suffix)
{
    VerbaLinea line = mmgr_line_over(out, capacity);
    mmgr_line_put(&line, path);
    mmgr_line_put(&line, suffix);
    const int formed = mmgr_line_ok(&line);
    (void)mmgr_line_finish(&line);
    return formed;
}

static int arto_compress(const ArtoArgs *args)
{
    const char *const source = args->argv[args->first_path];
    char crystal[ENTRY_PATH_CAPACITY];
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = sizeof(error), .val = 0);
    // A parent is a file, or a folder that is one store, as zarr keeps its chunks. The read finds the source's format,
    // and refuses a folder that holds none it reads
    if (!entry_exists(source))
    {
        arto_failed(source, "no such file or store", &error);
        return 0;
    }
    // a store's path may end in slashes, and its crystal then belongs beside the store and not inside it
    char stem[ENTRY_PATH_CAPACITY];
    unsigned long long stem_length = arto_length(source);
    while ((stem_length > 1ULL) && (source[stem_length - 1ULL] == '/'))
    {
        stem_length -= 1ULL;
    }
    if (stem_length >= sizeof(stem))
    {
        arto_failed(source, "the crystal's path is too long", &error);
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = stem, .src = source, .bytes = (size_t)stem_length);
    stem[stem_length] = '\0';
    // A parent of many images goes into a shard, a crystal for each image. An image over the memory budget goes into
    // one too, a crystal for each tile. A member names one image, and its crystal thus stands alone
    const unsigned long long lanes_most = args->memory / ENTRY_TILE_LANE_BYTES;
    unsigned long long images = 0ULL;
    int tiled = 0;
    if ((args->member == NULL) && (entry_shard_images(source, lanes_most, &images, &tiled, &error) == 0))
    {
        arto_failed(source, "its images were not counted", &error);
        return 0;
    }
    // a tile keeps the image's own axes, and an order of other axes thus has no tile to take it
    if ((tiled != 0) && (args->axes != NULL))
    {
        arto_failed(source, "-a takes no image tiled under -M", &error);
        return 0;
    }
    const int sharded = (images >= 2ULL) || (tiled != 0);
    const int named = (args->out != NULL) ? arto_suffixed(crystal, sizeof(crystal), args->out, "")
                                          : arto_suffixed(crystal, sizeof(crystal), stem,
                                                          sharded ? ENTRY_SHARD_SUFFIX : ENTRY_CRYSTAL_SUFFIX);
    if (named == 0)
    {
        arto_failed(source, "the crystal's path is too long", &error);
        return 0;
    }
    if (entry_exists(crystal) && (args->force == 0))
    {
        arto_failed(crystal, "exists; -f writes over it", &error);
        return 0;
    }
    unsigned int made = 0u;
    if (entry_directories_make(crystal, 0, &made) == 0)
    {
        arto_failed(crystal, "its folder was not made", &error);
        return 0;
    }
    EngineSampleRecord record;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &record, .bytes = sizeof(record), .val = 0);
    const EntryCrystalIngest ingest = {source,  args->member, args->axes, args->channel,
                                       crystal, &record,      &error,     lanes_most};
    if ((sharded ? entry_shard_ingest(&ingest) : entry_crystal_ingest(&ingest)) == 0)
    {
        entry_directories_remove(crystal, 0, made);
        arto_failed(source, "not compressed", &error);
        return 0;
    }
    char text[ARTO_LINE_BYTES];
    VerbaLinea line = mmgr_line_over(text, sizeof(text));
    mmgr_line_put(&line, crystal);
    mmgr_line_put(&line, ": ");
    if (sharded)
    {
        mmgr_line_decimal(&line, images, 1u);
        mmgr_line_put(&line, (tiled != 0) ? " images in crystals of their tiles, of " : " crystals, one an image, of ");
    }
    mmgr_line_decimal(&line, record.crystal_bytes, 1u);
    mmgr_line_put(&line, " bytes of ");
    mmgr_line_decimal(&line, record.raw_bytes, 1u);
    if (record.construction_bytes != 0ULL)
    {
        mmgr_line_put(&line, ", and a construction set of ");
        mmgr_line_decimal(&line, record.construction_bytes, 1u);
        mmgr_line_put(&line, " bytes");
    }
    mmgr_line_put(&line, ", sealed, read back and rebuilt, root ");
    entry_signum_text(&line, &record.root);
    if (record.parent_members != 0ULL)
    {
        mmgr_line_put(&line, ", its parent's ");
        mmgr_line_decimal(&line, record.parent_members, 1u);
        mmgr_line_put(&line, " members written again byte for byte");
    }
    mmgr_line_ch(&line, '\n');
    arto_say(0, &line);
    return 1;
}

static int arto_decompress(const ArtoArgs *args)
{
    const char *const crystal = args->argv[args->first_path];
    char folder[ENTRY_PATH_CAPACITY];
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = sizeof(error), .val = 0);
    const int named = (args->out != NULL) ? arto_suffixed(folder, sizeof(folder), args->out, "")
                                          : arto_suffixed(folder, sizeof(folder), crystal, ".parent");
    if (named == 0)
    {
        arto_failed(crystal, "the folder's path is too long", &error);
        return 0;
    }
    EngineView view;
    EngineSampleRecord record;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &record, .bytes = sizeof(record), .val = 0);
    if (entry_is_shard(crystal))
    {
        if (entry_shard_filed(crystal, folder, &record, &error) == 0)
        {
            arto_failed(crystal, "its parent was not written from its crystals", &error);
            return 0;
        }
        char said[ARTO_LINE_BYTES];
        VerbaLinea told = mmgr_line_over(said, sizeof(said));
        mmgr_line_put(&told, folder);
        mmgr_line_put(&told, ": the parent written again from every crystal, checked against its CRC-32 and size\n");
        arto_say(0, &told);
        return 1;
    }
    int loaded = 0;
    if (entry_view_opened(crystal, &view, &record, &loaded, &error) == 0)
    {
        arto_failed(crystal, (loaded == 0) ? "did not load against its seal" : "its parent has no shape", &error);
        return 0;
    }
    if (!entry_parent_bridged(&view.parent, &view.side))
    {
        engine_view_release(&view);
        arto_failed(crystal, "its parent's format has no bridge yet", &error);
        return 0;
    }
    const int filed = entry_parent_filed(&view, folder, &error);
    engine_view_release(&view);
    if (filed == 0)
    {
        arto_failed(crystal, "its parent was not written", &error);
        return 0;
    }
    char text[ARTO_LINE_BYTES];
    VerbaLinea line = mmgr_line_over(text, sizeof(text));
    mmgr_line_put(&line, folder);
    mmgr_line_put(&line, ": the parent written again, each member checked against its CRC-32 and size\n");
    arto_say(0, &line);
    return 1;
}

static int arto_test(const char *crystal)
{
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = sizeof(error), .val = 0);
    EngineStream head;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &head, .bytes = sizeof(head), .val = 0);
    EngineSampleRecord record;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &record, .bytes = sizeof(record), .val = 0);
    unsigned short *volume = NULL;
    EngineSignum root;
    // the members ask for the construction set beside the crystal, and so the check covers the pair
    EngineSideBytes side;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &side, .bytes = sizeof(side), .val = 0);
    // a shard's crystals share one construction set, and so its check writes the parent again in memory too
    const int sharded = entry_is_shard(crystal);
    if (sharded)
    {
        if (entry_shard_filed(crystal, NULL, &record, &error) == 0)
        {
            arto_failed(crystal, "did not verify against its seals and its parent", &error);
            return 0;
        }
        root = record.root;
    }
    else if (entry_crystal_loaded(crystal, &head, &volume, &root, &side, &record, &error) == 0)
    {
        arto_failed(crystal, "did not verify against its seal", &error);
        return 0;
    }
    engine_side_release(&side);
    platform_cell_released(volume, platform_place_g_program_owner);
    char text[ARTO_LINE_BYTES];
    VerbaLinea line = mmgr_line_over(text, sizeof(text));
    mmgr_line_put(&line, crystal);
    mmgr_line_put(&line, ": every node of its seal verifies, root ");
    entry_signum_text(&line, &root);
    mmgr_line_ch(&line, '\n');
    arto_say(0, &line);
    return 1;
}

// a line for each part of the shard at `shard`: each crystal's lanes, bytes and root, then the construction set's bytes
static int arto_shard_list(const char *shard)
{
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = sizeof(error), .val = 0);
    unsigned long long count = 0ULL;
    int ok = krep_shard_indexed(shard, NULL, NULL, 0ULL, &count, &error) != 0;
    KrepShardPart *const parts = ok ? (KrepShardPart *)platform_cell_cleared((size_t)count + 1u, sizeof(KrepShardPart),
                                                                             platform_place_g_program_owner, 0)
                                    : NULL;
    unsigned long long indexed = 0ULL;
    ok = ok && (parts != NULL) && (krep_shard_indexed(shard, NULL, parts, count, &indexed, &error) != 0) &&
         (indexed == count);
    for (unsigned long long part = 0ULL; ok && (part < count); part += 1ULL)
    {
        char text[ARTO_LINE_BYTES];
        VerbaLinea line = mmgr_line_over(text, sizeof(text));
        mmgr_line_put(&line, shard);
        mmgr_line_put(&line, " part ");
        mmgr_line_decimal(&line, part, 1u);
        mmgr_line_put(&line, ": ");
        if (parts[part].kind == KSH_PART_CRYSTAL)
        {
            EngineStream head;
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &head, .bytes = sizeof(head), .val = 0);
            EngineSeal seal;
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &seal, .bytes = sizeof(seal), .val = 0);
            // one crystal's bytes at a time, from the disk; the parse copies what it keeps
            unsigned char *const bytes =
                (unsigned char *)platform_cell_taken((size_t)parts[part].count + 1u, platform_place_g_program_owner, 0);
            KrepFileRead crystal = {bytes, parts[part].count, 0ULL, 0};
            ok = (bytes != NULL) && (krep_shard_part_read(shard, &parts[part], bytes, &error) != 0) &&
                 (krep_crystal_parse(&crystal, &head, &seal, &error) != 0);
            platform_cell_released(bytes, platform_place_g_program_owner);
            for (unsigned int axis = 0u; ok && (axis < 4u); axis += 1u)
            {
                mmgr_line_decimal(&line, head.extent[axis], 1u);
                mmgr_line_put(&line, (axis < 3u) ? " x " : "");
            }
            mmgr_line_put(&line, " lanes, ");
            mmgr_line_decimal(&line, parts[part].count, 1u);
            mmgr_line_put(&line, " bytes of ");
            mmgr_line_decimal(&line, ok ? (entry_lanes(head.extent) * 2ULL) : 0ULL, 1u);
            mmgr_line_put(&line, ", root ");
            entry_signum_text(&line, &seal.roots[ENGINE_SEAL_SAMPLE]);
            krep_crystal_release(&head);
            krep_seal_release(&seal);
        }
        else
        {
            mmgr_line_put(&line, "the construction set, ");
            mmgr_line_decimal(&line, parts[part].count, 1u);
            mmgr_line_put(&line, " bytes");
        }
        mmgr_line_ch(&line, '\n');
        arto_say(0, &line);
    }
    platform_cell_released(parts, platform_place_g_program_owner);
    if (ok == 0)
    {
        arto_failed(shard, "its parts did not read", &error);
    }
    return ok;
}

static int arto_list(const char *crystal)
{
    if (entry_is_shard(crystal))
    {
        return arto_shard_list(crystal);
    }
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = sizeof(error), .val = 0);
    EngineStream head;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &head, .bytes = sizeof(head), .val = 0);
    EngineSignum root;
    unsigned long long bytes = 0ULL;
    if ((krep_crystal_head(crystal, &head, &root, &error) == 0) || (platform_file_size(crystal, &bytes) == 0))
    {
        arto_failed(crystal, "its head did not read", &error);
        return 0;
    }
    char text[ARTO_LINE_BYTES];
    VerbaLinea line = mmgr_line_over(text, sizeof(text));
    mmgr_line_put(&line, crystal);
    mmgr_line_put(&line, ": ");
    for (unsigned int axis = 0u; axis < 4u; axis += 1u)
    {
        mmgr_line_decimal(&line, head.extent[axis], 1u);
        mmgr_line_put(&line, (axis < 3u) ? " x " : "");
    }
    mmgr_line_put(&line, " lanes, ");
    mmgr_line_decimal(&line, bytes, 1u);
    mmgr_line_put(&line, " bytes of ");
    mmgr_line_decimal(&line, entry_lanes(head.extent) * 2ULL, 1u);
    mmgr_line_put(&line, ", root ");
    entry_signum_text(&line, &root);
    mmgr_line_ch(&line, '\n');
    arto_say(0, &line);
    return 1;
}

// The milliseconds of each phase of the run on the error stream, one line each. Then the time that no phase holds,
// and the whole run, `total` nanoseconds
static void arto_phases_said(unsigned long long total)
{
    char text[ARTO_LINE_BYTES];
    VerbaLinea line = mmgr_line_over(text, sizeof(text));
    unsigned long long phased = 0ULL;
    for (unsigned int phase = 0u; phase < (unsigned int)ENTRY_PHASE_COUNT; phase += 1u)
    {
        const unsigned long long nanoseconds = entry_phase_nanoseconds((EntryPhase)phase);
        phased += nanoseconds;
        mmgr_line_put(&line, "arto: phase ");
        mmgr_line_put(&line, entry_phase_name((EntryPhase)phase));
        mmgr_line_put(&line, " ");
        mmgr_line_decimal(&line, nanoseconds / 1000000ULL, 1u);
        mmgr_line_put(&line, " ms\n");
    }
    mmgr_line_put(&line, "arto: phase other ");
    mmgr_line_decimal(&line, ((total > phased) ? (total - phased) : 0ULL) / 1000000ULL, 1u);
    mmgr_line_put(&line, " ms\narto: phase total ");
    mmgr_line_decimal(&line, total / 1000000ULL, 1u);
    mmgr_line_put(&line, " ms\n");
    arto_say(1, &line);
}

int program_main(int argc, char **argv)
{
    ArtoArgs args;
    if (arto_parsed(argc, argv, &args) == 0)
    {
        arto_usage();
        return 2;
    }
    const unsigned long long begun = platform_clock_ns();
    // the budget of the run, and the pool of the device at it where the program reaches one
    args.memory = entry_memory_budget(args.memory);
    int failed = 0;
    if (args.mode == ARTO_COMPRESS)
    {
        failed = arto_compress(&args) ? 0 : 1;
    }
    else if (args.mode == ARTO_DECOMPRESS)
    {
        failed = arto_decompress(&args) ? 0 : 1;
    }
    else
    {
        for (int at = args.first_path; at < argc; at += 1)
        {
            const int ok = (args.mode == ARTO_TEST) ? arto_test(argv[at]) : arto_list(argv[at]);
            failed |= (ok == 0) ? 1 : 0;
        }
    }
    if (args.phases != 0)
    {
        arto_phases_said(platform_clock_ns() - begun);
    }
    return failed;
}
