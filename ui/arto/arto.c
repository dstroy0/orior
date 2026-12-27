// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// arto.c: the compressor of a source into its crystal, on the host. It links the crystal's bridges of C in
// includes/compute/entry. It runs the bodies that the engine runs: the same read, code, seal, read back and bridge. It
// links no C library.
//
// `arto [-f] [-o <out.kcr>] [-m <member>] [-a <axes>] [-n <channel>] [-M <bytes>] [-P <goal,form,...>] <source>`
// compresses a source. A source is a file, or a folder that is one store, such as a zarr. The flag -P names what the
// coder favors among the forms of a crystal's stream (entry_crystal.h).
// `arto -d [-o <folder>] <in.kcr>` writes its parent again. `arto -t <in.kcr>...` checks each crystal, and
// `arto -l <in.kcr>...` reads each crystal's head. The flag -p with any run gives the time of each phase after it.
//
// `arto -F <folder> [-o <cache>] <in.kcr>...` mounts the crystals' parents at the folder, read only, until
// `fusermount3 -u <folder>`. A parent's files show at once. The bridge writes a parent into the cache only as a reader
// opens one of its files. A read waits for its own bytes alone. On Linux alone, through FUSE (platform_mount.h).
//
// `arto -N [-m <member>] [-a <axes>] [-n <channel>] [-M <bytes>] [-P <goal>] <source>` runs the sieve of the set N*
// over the source. It reports each term's bytes against kcr's crystal. It writes no file (arto_sieve.c). -P's goal
// picks the readers that the sieve offers. An image that -M tiles goes through the sieve one tile at a time.
//
// A FITS source of two or more images goes into a shard, <out.ksh>, a crystal for each image and the construction set
// they share.
//
// The flag -M is the memory arto works in. The platform places a pool of that many bytes, and the pool refuses a take
// past it. A FITS or TIFF image whose crystal does not fit it goes into a shard as a grid of square tiles. A tile that
// is not one value throughout has a crystal. With no -M the host's pool is the budget.
//
// A build that links the device (build_arto_device.sh) keeps the device's staging region in the host pool. Its tiles
// thus fit -M less that region, and the pool of the device takes the same bytes. Where -M names none, the default
// pool of the device is the budget, and a large image there goes into tiles too. A decode or a check on the device
// takes the -M of the compress. The lower of a crystal takes its lanes on the device.
// Each call above takes a .ksh where it takes a .kcr
#include "../../includes/compute/entry/entry_crystal.h"
#include "../../includes/file_defs/krep/disk/krep_disk.h"
#include "../../includes/platform/platform.h"
#include "../../includes/platform/platform_mount.h"
#include "arto_sieve.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_atomic.h"
#include "memoria_operor/memoria_operor.h"

// The pool where no -M names one. A crystal holds a whole sample in memory while it codes, and the pool takes its
// pages only as the program touches them
static const unsigned long long s_pool_bytes = 1ULL << 33;

#define ARTO_LINE_BYTES 4096u

#define ARTO_COMPRESS 0u
#define ARTO_DECOMPRESS 1u
#define ARTO_TEST 2u
#define ARTO_LIST 3u
#define ARTO_MOUNT 4u
#define ARTO_SIEVE 5u

typedef struct
{
    unsigned int mode;
    int force;
    // 1 where -p asks for the time of each phase after the run
    int phases;
    // 1 where -s asks for a seal (.ksg) beside each file of the crystal
    int sealed;
    const char *out;
    // the folder that -F mounts
    const char *folder;
    const char *member;
    const char *axes;
    unsigned int channel;
    unsigned long long memory;
    // what -P asks the coder to favor among the forms (entry_crystal.h)
    EntryPrefer prefer;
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

// 1 where the `length` bytes at `word` are the text `name`
static int arto_word_is(const char *word, unsigned long long length, const char *name)
{
    unsigned long long at = 0ULL;
    while ((at < length) && (name[at] != '\0') && (name[at] == word[at]))
    {
        at += 1ULL;
    }
    return (at == length) && (name[at] == '\0');
}

// The preference that -P names: goals and forms, split by commas. One goal at most, and the size where -P names none.
// The forms that -P names make the set, and every form is in it where -P names none. 0 where a word names neither
static int arto_preferred(const char *text, EntryPrefer *prefer)
{
    static const char *const goal_names[3] = {"size", "encode", "decode"};
    static const unsigned int goal_values[3] = {ENTRY_GOAL_SIZE, ENTRY_GOAL_ENCODE, ENTRY_GOAL_DECODE};
    static const char *const form_names[5] = {"words", "ranks", "flat", "bytes", "raw"};
    static const unsigned int form_values[5] = {ENTRY_FORM_WORDS, ENTRY_FORM_RANKS, ENTRY_FORM_FLAT, ENTRY_FORM_BYTES,
                                                ENTRY_FORM_RAW};
    prefer->goal = ENTRY_GOAL_SIZE;
    prefer->forms = 0u;
    unsigned int goals = 0u;
    const char *word = text;
    for (;;)
    {
        unsigned long long length = 0ULL;
        while ((word[length] != '\0') && (word[length] != ','))
        {
            length += 1ULL;
        }
        int known = 0;
        for (unsigned int at = 0u; at < 3u; at += 1u)
        {
            const int named = arto_word_is(word, length, goal_names[at]);
            prefer->goal = named ? goal_values[at] : prefer->goal;
            goals += named ? 1u : 0u;
            known |= named;
        }
        for (unsigned int at = 0u; at < 5u; at += 1u)
        {
            const int named = arto_word_is(word, length, form_names[at]);
            prefer->forms |= named ? form_values[at] : 0u;
            known |= named;
        }
        if ((known == 0) || (goals > 1u))
        {
            return 0;
        }
        if (word[length] == '\0')
        {
            return 1;
        }
        word = &word[length + 1ULL];
    }
}

static void arto_say(int errors, VerbaLinea *line)
{
    if (mmgr_line_ok(line))
    {
        const embed_word length = mmgr_line_finish(line);
        platform_terminal_write(errors, line->out, length);
    }
}

static void arto_text(int errors, const char *text)
{
    platform_terminal_write(errors, text, arto_length(text));
}

static void arto_usage(void)
{
    arto_text(1,
              "use: arto [-f] [-s] [-o <out.kcr>] [-m <member>] [-a <axes>] [-n <channel>] [-M <bytes>]\n"
              "     [-P <goal,form,...>] <source>\n"
              "     a source is a file, or a folder that is one store, such as a zarr\n"
              "     arto -d [-o <folder>] <in.kcr>\n"
              "     arto -t <in.kcr>...\n"
              "     arto -l <in.kcr>...\n"
              "     arto -F <folder> [-o <cache>] <in.kcr>...\n"
              "     arto -N [-m <member>] [-a <axes>] [-n <channel>] [-M <bytes>] [-P <goal>] <source>\n"
              "     -N runs the sieve of the noise catalog over the source and writes no file. Under the size\n"
              "     it offers each reader with a term, and under the encode or the decode only those that pay alone.\n"
              "     An image that -M tiles runs the sieve over each tile, one tile in memory at a time\n"
              "     -F mounts each parent at <folder>/<in.kcr>.parent, read only, and writes a parent into the\n"
              "     cache (<folder>.cache where -o names none) as a reader opens one of its files; Linux alone\n"
              "     a FITS source of many images gives <source>.ksh, a shard, and -d, -t and -l take it\n"
              "     a zarr store whose chunks are raw, zstd, or blosc of lz4 gives a shard too, and -d writes each\n"
              "     file back\n"
              "     -M is the bytes of arto's memory, the pool where none is named; a FITS or TIFF image whose\n"
              "     crystal passes it goes into a shard as tiles, and -a names the axes of a TIFF's tiles\n"
              "     -s writes a seal (.ksg) beside each file of the crystal; arto writes none without it\n"
              "     -p with any run gives the milliseconds of each phase of the work after it\n"
              "     -P names what the coder favors: one goal of size (the default), encode or decode, and the\n"
              "     forms it may take, words, ranks, flat, bytes and raw (all where none is named). The size codes\n"
              "     each form and keeps the least. The encode and the decode code the one form whose coder runs\n"
              "     over the fewest lanes, and the words keep the tower's code. The flat, bytes and raw forms of\n"
              "     the words code there only where the set names no words. The words stay where no form named\n"
              "     holds\n");
}

// The failure of one path: the path, what failed, and the engine's error, its type, its part, its site and the status
// the system gave
static void arto_failed(const char *path, const char *what, const EngineError *error)
{
    char text[ARTO_LINE_BYTES];
    VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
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
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args, .bytes = EMBED_SIZEOF(*args), .val = 0);
    args->argc = argc;
    args->argv = argv;
    int at = 1;
    while ((at < argc) && (argv[at][0] == '-') && (argv[at][1] != '\0'))
    {
        const char *const word = argv[at];
        const int valued = arto_same(word, "-o") || arto_same(word, "-m") || arto_same(word, "-a") ||
                           arto_same(word, "-n") || arto_same(word, "-M") || arto_same(word, "-F") ||
                           arto_same(word, "-P");
        if (valued && ((at + 1) >= argc))
        {
            return 0;
        }
        if (arto_same(word, "-F"))
        {
            args->mode = ARTO_MOUNT;
            args->folder = argv[at + 1];
        }
        else if (arto_same(word, "-d"))
        {
            args->mode = ARTO_DECOMPRESS;
        }
        else if (arto_same(word, "-t"))
        {
            args->mode = ARTO_TEST;
        }
        else if (arto_same(word, "-N"))
        {
            args->mode = ARTO_SIEVE;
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
        else if (arto_same(word, "-s"))
        {
            args->sealed = 1;
        }
        else if (arto_same(word, "-o"))
        {
            args->out = argv[at + 1];
        }
        else if (arto_same(word, "-P"))
        {
            if (arto_preferred(argv[at + 1], &args->prefer) == 0)
            {
                return 0;
            }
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
            const char *end = EMBED_NULL;
            const unsigned long long channel =
                EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = argv[at + 1], .end = &end, .base = 10);
            if ((end == EMBED_NULL) || (*end != '\0') || (end == argv[at + 1]) || (channel > 0xFFFFFFFFULL))
            {
                return 0;
            }
            args->channel = (unsigned int)channel;
        }
        else if (arto_same(word, "-M"))
        {
            const char *end = EMBED_NULL;
            const unsigned long long memory =
                EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = argv[at + 1], .end = &end, .base = 10);
            // a budget under one lane's working bytes holds no crystal at all
            if ((end == EMBED_NULL) || (*end != '\0') || (end == argv[at + 1]) || (memory < ENTRY_TILE_LANE_BYTES))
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
    // a compress and a decompress take one path, since -o names one output. A mount takes many, its parents side by
    // side. The sieve prices every form. A form that -P names there would change nothing
    const int formless = (args->mode != ARTO_SIEVE) || (args->prefer.forms == 0u);
    return (paths >= 1) && formless &&
           ((args->mode == ARTO_TEST) || (args->mode == ARTO_LIST) || (args->mode == ARTO_MOUNT) || (paths == 1));
}

// The pool of the run: the bytes that -M names, as the window's pool is the budget its setting names. The words
// parse before the pool is there, and the parse takes no cell. Words that do not parse leave the default, and
// program_main then refuses them
unsigned long long program_pool_bytes(int count, char **words)
{
    ArtoArgs args;
    return (arto_parsed(count, words, &args) && (args.memory != 0ULL)) ? args.memory : s_pool_bytes;
}

// `path` with `suffix` after it, into `out`. 0 where it does not fit
static int arto_suffixed(char *out, embed_word capacity, const char *path, const char *suffix)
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
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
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
    if (stem_length >= EMBED_SIZEOF(stem))
    {
        arto_failed(source, "the crystal's path is too long", &error);
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = stem, .src = source, .bytes = (embed_word)stem_length);
    stem[stem_length] = '\0';
    // A parent of many images goes into a shard, a crystal for each image. An image over the memory budget goes into
    // one too, a crystal for each tile. A member names one image, and its crystal thus stands alone
    const unsigned long long lanes_most = args->memory / ENTRY_TILE_LANE_BYTES;
    unsigned long long images = 0ULL;
    int tiled = 0;
    if ((args->member == EMBED_NULL) &&
        (entry_shard_images(source, args->axes, lanes_most, &images, &tiled, &error) == 0))
    {
        arto_failed(source, "its images were not counted", &error);
        return 0;
    }
    // A tile of a FITS or zarr image keeps the image's own axes, and an order of other axes has no tile to take it. A
    // TIFF grid takes the axes of -a (entry_shard_images)
    if ((tiled != 0) && (args->axes != EMBED_NULL) && (entry_parent_format(source) != KREP_PARENT_TIFF))
    {
        arto_failed(source, "-a takes no image tiled under -M", &error);
        return 0;
    }
    // A zarr store's files come back from its shard alone. A store of one image thus goes into a shard too
    const int sharded =
        (images >= 2ULL) || (tiled != 0) || ((images != 0ULL) && (entry_parent_format(source) == KREP_PARENT_ZARR));
    const int named = (args->out != EMBED_NULL) ? arto_suffixed(crystal, EMBED_SIZEOF(crystal), args->out, "")
                                                : arto_suffixed(crystal, EMBED_SIZEOF(crystal), stem,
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
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &record, .bytes = EMBED_SIZEOF(record), .val = 0);
    const EntryCrystalIngest ingest = {source,  args->member, args->axes, args->channel, crystal,
                                       &record, &error,       lanes_most, args->prefer};
    if ((sharded ? entry_shard_ingest(&ingest) : entry_crystal_ingest(&ingest)) == 0)
    {
        entry_directories_remove(crystal, 0, made);
        arto_failed(source, "not compressed", &error);
        return 0;
    }
    char text[ARTO_LINE_BYTES];
    VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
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
    // the forms that the crystals kept: one form for a crystal, and each that a shard's crystals kept. Their names are
    // those of -P, in the order of the bits of EntryForm
    static const char *const kept_names[5] = {"words", "ranks", "flat", "bytes", "raw"};
    const unsigned long long forms = (record.forms != 0ULL) ? record.forms : (unsigned long long)ENTRY_FORM_WORDS;
    const char *join = ", as ";
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        if ((forms & (1ULL << at)) != 0ULL)
        {
            mmgr_line_put(&line, join);
            mmgr_line_put(&line, kept_names[at]);
            join = " and as ";
        }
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
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    const int named = (args->out != EMBED_NULL) ? arto_suffixed(folder, EMBED_SIZEOF(folder), args->out, "")
                                                : arto_suffixed(folder, EMBED_SIZEOF(folder), crystal, ".parent");
    if (named == 0)
    {
        arto_failed(crystal, "the folder's path is too long", &error);
        return 0;
    }
    EngineView view;
    EngineSampleRecord record;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &record, .bytes = EMBED_SIZEOF(record), .val = 0);
    if (entry_is_shard(crystal))
    {
        if (entry_shard_filed(crystal, folder, EMBED_NULL, args->memory / ENTRY_TILE_LANE_BYTES, &record, &error) == 0)
        {
            arto_failed(crystal, "its parent was not written from its crystals", &error);
            return 0;
        }
        char said[ARTO_LINE_BYTES];
        VerbaLinea told = mmgr_line_over(said, EMBED_SIZEOF(said));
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
    const int filed = entry_parent_filed(&view, folder, EMBED_NULL, &error);
    engine_view_release(&view);
    if (filed == 0)
    {
        arto_failed(crystal, "its parent was not written", &error);
        return 0;
    }
    char text[ARTO_LINE_BYTES];
    VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
    mmgr_line_put(&line, folder);
    mmgr_line_put(&line, ": the parent written again, each member checked against its CRC-32 and size\n");
    arto_say(0, &line);
    return 1;
}

// The crystal or shard at `crystal` checked against its seals. A shard's grid loads in batches under `lanes_most`
static int arto_test(const char *crystal, unsigned long long lanes_most)
{
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    EngineStream head;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &head, .bytes = EMBED_SIZEOF(head), .val = 0);
    EngineSampleRecord record;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &record, .bytes = EMBED_SIZEOF(record), .val = 0);
    unsigned short *volume = EMBED_NULL;
    EngineSignum root;
    // the members ask for the construction set beside the crystal, and so the check covers the pair
    EngineSideBytes side;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &side, .bytes = EMBED_SIZEOF(side), .val = 0);
    // a shard's crystals share one construction set, and so its check writes the parent again in memory too
    const int sharded = entry_is_shard(crystal);
    if (sharded)
    {
        if (entry_shard_filed(crystal, EMBED_NULL, EMBED_NULL, lanes_most, &record, &error) == 0)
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
    VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
    mmgr_line_put(&line, crystal);
    mmgr_line_put(&line, ": every root of its seal verifies, root ");
    entry_signum_text(&line, &root);
    mmgr_line_ch(&line, '\n');
    arto_say(0, &line);
    return 1;
}

// a line for each part of the shard at `shard`: each crystal's lanes, bytes and root, then the construction set's bytes
static int arto_shard_list(const char *shard)
{
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    unsigned long long count = 0ULL;
    int ok = krep_shard_indexed(shard, EMBED_NULL, EMBED_NULL, 0ULL, &count, &error) != 0;
    // the parts and each crystal's bytes end with this call: cells of the temporary tier
    KrepShardPart *const parts =
        ok ? (KrepShardPart *)platform_cell_cleared((embed_word)count + 1u, EMBED_SIZEOF(KrepShardPart),
                                                    platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
           : EMBED_NULL;
    unsigned long long indexed = 0ULL;
    // the first crystal reads against a base of all 0, and each later one against the first one's words (kcr.h)
    unsigned long long base[KREP_CRYSTAL_HEAD_WORDS] = {0ULL};
    int based = 0;
    ok = ok && (parts != EMBED_NULL) && (krep_shard_indexed(shard, EMBED_NULL, parts, count, &indexed, &error) != 0) &&
         (indexed == count);
    for (unsigned long long part = 0ULL; ok && (part < count); part += 1ULL)
    {
        char text[ARTO_LINE_BYTES];
        VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
        mmgr_line_put(&line, shard);
        mmgr_line_put(&line, " part ");
        mmgr_line_decimal(&line, part, 1u);
        mmgr_line_put(&line, ": ");
        if (parts[part].kind == KSH_PART_CRYSTAL)
        {
            EngineStream head;
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &head, .bytes = EMBED_SIZEOF(head), .val = 0);
            EngineSeal seal;
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &seal, .bytes = EMBED_SIZEOF(seal), .val = 0);
            // one crystal's bytes at a time, from the disk; the parse copies what it keeps
            unsigned char *const bytes = (unsigned char *)platform_cell_taken(
                (embed_word)parts[part].count + 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
            KrepFileRead crystal = {bytes, parts[part].count, 0ULL, 0};
            ok = (bytes != EMBED_NULL) && (krep_shard_part_read(shard, &parts[part], bytes, &error) != 0) &&
                 (krep_crystal_parse(&crystal, &head, &seal, base, &error) != 0);
            if (ok && !based)
            {
                krep_crystal_words(&head, base);
                based = 1;
            }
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
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    EngineStream head;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &head, .bytes = EMBED_SIZEOF(head), .val = 0);
    EngineSignum root;
    unsigned long long bytes = 0ULL;
    if ((krep_crystal_head(crystal, &head, &root, &error) == 0) || (platform_file_size(crystal, &bytes) == 0))
    {
        arto_failed(crystal, "its head did not read", &error);
        return 0;
    }
    char text[ARTO_LINE_BYTES];
    VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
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

// A mount (-F) shows each crystal's parent as files in a folder, as -d would write them. The bridge writes a parent
// into the cache only when a reader opens one of its files. A shard's bridge writes a piece at a time. A read thus
// waits for its own bytes alone, and the place of those bytes in the order of the pieces sets the wait. The bytes on
// the disk count by blocks, and a read answers once each block that it covers is whole
#define ARTO_MOUNT_BLOCK 65536ULL

// what the worker made of a crystal: none asked for it yet, a reader asked, the worker wrote its parent, or it failed
#define ARTO_CRYSTAL_IDLE 0u
#define ARTO_CRYSTAL_ASKED 1u
#define ARTO_CRYSTAL_WRITTEN 2u
#define ARTO_CRYSTAL_FAILED 3u

typedef struct
{
    const char *path;
    unsigned long long first;
    unsigned long long files;
    embed_atomic_u32 state;
} ArtoMountCrystal;

typedef struct
{
    unsigned long long crystal;
    // the bytes on the disk of each block, which the worker adds and the mount's thread reads
    embed_atomic_u32 *filled;
} ArtoMountFile;

// The mount and its worker. The mount's thread calls arto_mount_opened and arto_mount_read. The worker writes one
// parent at a time, in the order that readers asked for them. `taken` is the worker's alone, and a worker that
// starts after another ended reads it after the join
typedef struct
{
    PlatformMount mount;
    const char *cache;
    ArtoMountCrystal *crystals;
    unsigned long long crystal_count;
    PlatformMountFile *files;
    ArtoMountFile *held;
    unsigned long long file_count;
    char *names;
    unsigned long long names_used;
    unsigned long long names_capacity;
    // the crystal that the listing reads, and 1 where the listing only counts
    unsigned long long listing;
    int counting;
    unsigned long long *asked;
    embed_atomic_u64 asked_count;
    unsigned long long taken;
    // the crystal whose parent the worker writes, for the word of each piece
    unsigned long long bridging;
    // the budget in lanes, under which a shard's grid loads in batches
    unsigned long long lanes_most;
    embed_atomic_u32 working;
    embed_atomic_u32 stopping;
    PlatformWorker worker;
    int worker_started;
} ArtoMountCtx;

static ArtoMountCtx s_mount;

// the name of the crystal's path after its last folder
static const char *arto_base(const char *path)
{
    const char *base = path;
    for (const char *at = path; *at != '\0'; at += 1)
    {
        base = (*at == '/') ? (at + 1) : base;
    }
    return base;
}

// `path` under the cache into `out`: the cache, a slash, then the path. 0 where it does not fit
static int arto_cached(const ArtoMountCtx *ctx, const char *path, char *out, embed_word capacity)
{
    VerbaLinea line = mmgr_line_over(out, capacity);
    mmgr_line_put(&line, ctx->cache);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, path);
    const int formed = mmgr_line_ok(&line);
    (void)mmgr_line_finish(&line);
    return formed;
}

// One file of the listed crystal: in the counting pass its count and the bytes of its path, else its place in the
// tree. Its path is the crystal's name with ".parent", as -d names the folder, then the member's name
static int arto_mount_listed(void *context, const char *name, unsigned long long name_length, unsigned long long bytes)
{
    ArtoMountCtx *const ctx = (ArtoMountCtx *)context;
    const char *const base = arto_base(ctx->crystals[ctx->listing].path);
    const unsigned long long length = arto_length(base) + 8ULL + name_length + 1ULL;
    if (ctx->counting)
    {
        ctx->names_capacity += length;
        ctx->file_count += 1ULL;
        return 1;
    }
    const unsigned long long blocks = (bytes + ARTO_MOUNT_BLOCK - 1ULL) / ARTO_MOUNT_BLOCK;
    // the mount serves the file's blocks until it ends, and no call holds that life: the persistent tier
    embed_atomic_u32 *const filled = (embed_atomic_u32 *)platform_cell_cleared(
        (embed_word)((blocks != 0ULL) ? blocks : 1ULL), EMBED_SIZEOF(embed_atomic_u32), platform_place_g_program_owner,
        PLATFORM_TIER_PERSISTENT);
    if ((filled == EMBED_NULL) || ((ctx->names_used + length) > ctx->names_capacity))
    {
        platform_cell_released(filled, platform_place_g_program_owner);
        return 0;
    }
    char *const text = ctx->names + ctx->names_used;
    VerbaLinea line = mmgr_line_over(text, (embed_word)length);
    mmgr_line_put(&line, base);
    mmgr_line_put(&line, ".parent/");
    for (unsigned long long at = 0ULL; at < name_length; at += 1ULL)
    {
        mmgr_line_ch(&line, name[at]);
    }
    const int formed = mmgr_line_ok(&line);
    (void)mmgr_line_finish(&line);
    ctx->names_used += length;
    ctx->files[ctx->file_count].path = text;
    ctx->files[ctx->file_count].bytes = bytes;
    ctx->held[ctx->file_count].crystal = ctx->listing;
    ctx->held[ctx->file_count].filled = filled;
    ctx->file_count += 1ULL;
    return formed;
}

// The word of the bridge: `count` bytes of the crystal's file `file` from `at` are on the disk. Each block that it
// fills wakes the mount, since a read that waits may need it. 0 stops the bridge as the mount ends
static int arto_mount_placed(void *context, unsigned long long file, unsigned long long at, unsigned long long count)
{
    ArtoMountCtx *const ctx = (ArtoMountCtx *)context;
    const ArtoMountCrystal *const crystal = &ctx->crystals[ctx->bridging];
    if ((file >= crystal->files) || (at > ctx->files[crystal->first + file].bytes) ||
        (count > (ctx->files[crystal->first + file].bytes - at)))
    {
        return 0;
    }
    const unsigned long long bytes = ctx->files[crystal->first + file].bytes;
    embed_atomic_u32 *const filled = ctx->held[crystal->first + file].filled;
    const unsigned long long end = at + count;
    int whole = 0;
    for (unsigned long long block = at / ARTO_MOUNT_BLOCK; (count != 0ULL) && ((block * ARTO_MOUNT_BLOCK) < end);
         block += 1ULL)
    {
        const unsigned long long from = (block * ARTO_MOUNT_BLOCK > at) ? (block * ARTO_MOUNT_BLOCK) : at;
        const unsigned long long block_end = (block + 1ULL) * ARTO_MOUNT_BLOCK;
        const unsigned long long to = (block_end < end) ? block_end : end;
        const unsigned long long size = ((block_end < bytes) ? block_end : bytes) - (block * ARTO_MOUNT_BLOCK);
        // a block holds 65536 bytes at most, which a 32-bit word holds
        const EmbedAtomicU32FetchAddCfg add = {&filled[block], (embed_u32)(to - from)};
        const unsigned long long before = embed_atomic_u32_fetch_add(&add);
        whole |= ((before + (to - from)) == size) ? 1 : 0;
    }
    if (whole)
    {
        platform_mount_woken(&ctx->mount);
    }
    const EmbedAtomicU32LoadCfg stopping = {&ctx->stopping};
    return embed_atomic_u32_load(&stopping) == 0u;
}

// One crystal's parent written into the cache, the word of each piece to the mount as it lands
static void arto_mount_bridged(ArtoMountCtx *ctx, unsigned long long crystal)
{
    const char *const path = ctx->crystals[crystal].path;
    char folder[ENTRY_PATH_CAPACITY];
    char named[ENTRY_PATH_CAPACITY];
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    EngineSampleRecord record;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &record, .bytes = EMBED_SIZEOF(record), .val = 0);
    ctx->bridging = crystal;
    const EntryFileHeard heard = {arto_mount_placed, ctx};
    int ok = arto_suffixed(named, EMBED_SIZEOF(named), arto_base(path), ".parent") &&
             arto_cached(ctx, named, folder, EMBED_SIZEOF(folder));
    if (ok && entry_is_shard(path))
    {
        ok = entry_shard_filed(path, folder, &heard, ctx->lanes_most, &record, &error);
    }
    else if (ok)
    {
        EngineView view;
        int loaded = 0;
        ok = entry_view_opened(path, &view, &record, &loaded, &error);
        if (ok)
        {
            ok = entry_parent_filed(&view, folder, &heard, &error);
            engine_view_release(&view);
        }
    }
    const EmbedAtomicU32StoreCfg state = {&ctx->crystals[crystal].state,
                                          ok ? ARTO_CRYSTAL_WRITTEN : ARTO_CRYSTAL_FAILED};
    embed_atomic_u32_store(&state);
    // a read that waits on this crystal answers now, with its bytes or with an error
    platform_mount_woken(&ctx->mount);
    if (ok == 0)
    {
        const EmbedAtomicU32LoadCfg stopping = {&ctx->stopping};
        arto_failed(path,
                    (embed_atomic_u32_load(&stopping) != 0u) ? "its parent stopped as the mount ended"
                                                             : "its parent was not written, and its reads fail",
                    &error);
        return;
    }
    char text[ARTO_LINE_BYTES];
    VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
    mmgr_line_put(&line, path);
    mmgr_line_put(&line, ": its parent written to ");
    mmgr_line_put(&line, folder);
    mmgr_line_put(&line, ", each file checked against its CRC-32 and size\n");
    arto_say(0, &line);
}

// The worker: each crystal that a reader asked for, in turn. It ends where none waits, and the mount's thread starts
// the next worker. The two swap `working` from 0 to 1, and so one of them alone goes on with a crystal asked late
static void arto_mount_work(void *context)
{
    ArtoMountCtx *const ctx = (ArtoMountCtx *)context;
    const EmbedAtomicU64LoadCfg asked = {&ctx->asked_count};
    const EmbedAtomicU32LoadCfg stopping = {&ctx->stopping};
    for (;;)
    {
        while ((ctx->taken < embed_atomic_u64_load(&asked)) && (embed_atomic_u32_load(&stopping) == 0u))
        {
            arto_mount_bridged(ctx, ctx->asked[ctx->taken]);
            ctx->taken += 1ULL;
        }
        const EmbedAtomicU32StoreCfg idle = {&ctx->working, 0u};
        embed_atomic_u32_store(&idle);
        unsigned int none = 0u;
        const EmbedAtomicU32SwapIfCfg again = {&ctx->working, (embed_u32 *)&none, 1u};
        if ((ctx->taken == embed_atomic_u64_load(&asked)) || (embed_atomic_u32_load(&stopping) != 0u) ||
            !embed_atomic_u32_swap_if(&again))
        {
            return;
        }
    }
}

// A reader opened a file of the crystal: the first open asks the worker for its parent. A crystal that failed refuses
// the open
static int arto_mount_opened(void *context, unsigned long long index)
{
    ArtoMountCtx *const ctx = (ArtoMountCtx *)context;
    const unsigned long long crystal = ctx->held[index].crystal;
    unsigned int idle = ARTO_CRYSTAL_IDLE;
    const EmbedAtomicU32SwapIfCfg ask = {&ctx->crystals[crystal].state, (embed_u32 *)&idle, ARTO_CRYSTAL_ASKED};
    if (embed_atomic_u32_swap_if(&ask))
    {
        const EmbedAtomicU64LoadCfg asked = {&ctx->asked_count};
        const unsigned long long count = embed_atomic_u64_load(&asked);
        ctx->asked[count] = crystal;
        const EmbedAtomicU64StoreCfg added = {&ctx->asked_count, count + 1ULL};
        embed_atomic_u64_store(&added);
        unsigned int none = 0u;
        const EmbedAtomicU32SwapIfCfg start = {&ctx->working, (embed_u32 *)&none, 1u};
        if (embed_atomic_u32_swap_if(&start))
        {
            // the worker before ended already or ends now, since it found `working` at 0 and lost the swap
            if (ctx->worker_started)
            {
                platform_worker_joined(&ctx->worker);
            }
            ctx->worker_started = platform_worker_started(&ctx->worker, arto_mount_work, ctx);
            if (ctx->worker_started == 0)
            {
                const EmbedAtomicU32StoreCfg failed = {&ctx->crystals[crystal].state, ARTO_CRYSTAL_FAILED};
                embed_atomic_u32_store(&failed);
                const EmbedAtomicU32StoreCfg idle_again = {&ctx->working, 0u};
                embed_atomic_u32_store(&idle_again);
            }
        }
    }
    const EmbedAtomicU32LoadCfg state = {&ctx->crystals[crystal].state};
    return embed_atomic_u32_load(&state) != ARTO_CRYSTAL_FAILED;
}

// `count` bytes of file `index` from `at`, from the cache once every block they cover is on the disk
static long long arto_mount_read(void *context, unsigned long long index, unsigned long long at, unsigned char *out,
                                 unsigned long long count)
{
    const ArtoMountCtx *const ctx = (const ArtoMountCtx *)context;
    const EmbedAtomicU32LoadCfg seen = {&ctx->crystals[ctx->held[index].crystal].state};
    const unsigned int state = embed_atomic_u32_load(&seen);
    if (state == ARTO_CRYSTAL_FAILED)
    {
        return -1LL;
    }
    const unsigned long long bytes = ctx->files[index].bytes;
    for (unsigned long long block = at / ARTO_MOUNT_BLOCK; (block * ARTO_MOUNT_BLOCK) < (at + count); block += 1ULL)
    {
        const unsigned long long block_end = (block + 1ULL) * ARTO_MOUNT_BLOCK;
        const unsigned long long size = ((block_end < bytes) ? block_end : bytes) - (block * ARTO_MOUNT_BLOCK);
        const EmbedAtomicU32LoadCfg filled = {&ctx->held[index].filled[block]};
        if (embed_atomic_u32_load(&filled) != size)
        {
            // a parent written whole has every block, and so one short of its bytes is an error
            return (state == ARTO_CRYSTAL_WRITTEN) ? -1LL : PLATFORM_MOUNT_LATER;
        }
    }
    char cached[ENTRY_PATH_CAPACITY];
    unsigned long long got = 0ULL;
    const int read = arto_cached(ctx, ctx->files[index].path, cached, EMBED_SIZEOF(cached)) &&
                     platform_file_read_at(cached, at, out, count, &got) && (got == count);
    // a read is at max the mount's 131072 bytes, which a long long holds
    return read ? (long long)count : -1LL;
}

// The files of every crystal, read from their heads and construction sets: once to count them and once to place
// them. 0 with the failure said
static int arto_mount_tree(ArtoMountCtx *ctx)
{
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    unsigned long long counted = 0ULL;
    for (int pass = 0; pass < 2; pass += 1)
    {
        ctx->counting = (pass == 0);
        ctx->file_count = 0ULL;
        for (unsigned long long crystal = 0ULL; crystal < ctx->crystal_count; crystal += 1ULL)
        {
            ctx->listing = crystal;
            ctx->crystals[crystal].first = ctx->file_count;
            if (entry_parent_listed(ctx->crystals[crystal].path, arto_mount_listed, ctx, &error) == 0)
            {
                arto_failed(ctx->crystals[crystal].path, "its files did not list from its construction set", &error);
                return 0;
            }
            ctx->crystals[crystal].files = ctx->file_count - ctx->crystals[crystal].first;
        }
        if (pass == 0)
        {
            counted = ctx->file_count;
            // the mount serves the tree until it ends, and no call holds that life: the persistent tier
            ctx->files =
                (PlatformMountFile *)platform_cell_cleared((embed_word)counted + 1u, EMBED_SIZEOF(PlatformMountFile),
                                                           platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
            ctx->held =
                (ArtoMountFile *)platform_cell_cleared((embed_word)counted + 1u, EMBED_SIZEOF(ArtoMountFile),
                                                       platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
            ctx->names = (char *)platform_cell_taken((embed_word)ctx->names_capacity + 1u,
                                                     platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
            if ((ctx->files == EMBED_NULL) || (ctx->held == EMBED_NULL) || (ctx->names == EMBED_NULL))
            {
                arto_text(1, "arto: the mount's tree takes more memory than -M gives\n");
                return 0;
            }
        }
    }
    return ctx->file_count == counted;
}

// The cells of the mount back to the pool, and the files that it wrote into the cache removed
static void arto_mount_released(ArtoMountCtx *ctx)
{
    for (unsigned long long file = 0ULL; (ctx->held != EMBED_NULL) && (file < ctx->file_count); file += 1ULL)
    {
        char cached[ENTRY_PATH_CAPACITY];
        if (arto_cached(ctx, ctx->files[file].path, cached, EMBED_SIZEOF(cached)))
        {
            (void)platform_file_removed(cached);
        }
        platform_cell_released(ctx->held[file].filled, platform_place_g_program_owner);
    }
    platform_cell_released(ctx->held, platform_place_g_program_owner);
    platform_cell_released(ctx->files, platform_place_g_program_owner);
    platform_cell_released(ctx->names, platform_place_g_program_owner);
    platform_cell_released(ctx->asked, platform_place_g_program_owner);
    platform_cell_released(ctx->crystals, platform_place_g_program_owner);
}

static int arto_mount(const ArtoArgs *args)
{
    ArtoMountCtx *const ctx = &s_mount;
    char cache[ENTRY_PATH_CAPACITY];
    // the cache sits beside the mount where -o names none, since a cache under the mount would hide behind it
    const int named = (args->out != EMBED_NULL) ? arto_suffixed(cache, EMBED_SIZEOF(cache), args->out, "")
                                                : arto_suffixed(cache, EMBED_SIZEOF(cache), args->folder, ".cache");
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    if ((named == 0) || (platform_folders_made(cache, 0700u) == 0))
    {
        arto_failed(cache, "the cache folder was not made", &error);
        return 0;
    }
    ctx->cache = cache;
    ctx->lanes_most = args->memory / ENTRY_TILE_LANE_BYTES;
    ctx->crystal_count = (unsigned long long)(args->argc - args->first_path);
    // the mount serves the crystals until it ends, and no call holds that life: the persistent tier
    ctx->crystals =
        (ArtoMountCrystal *)platform_cell_cleared((embed_word)ctx->crystal_count, EMBED_SIZEOF(ArtoMountCrystal),
                                                  platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    ctx->asked =
        (unsigned long long *)platform_cell_cleared((embed_word)ctx->crystal_count, EMBED_SIZEOF(unsigned long long),
                                                    platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    int ok = (ctx->crystals != EMBED_NULL) && (ctx->asked != EMBED_NULL);
    for (unsigned long long crystal = 0ULL; ok && (crystal < ctx->crystal_count); crystal += 1ULL)
    {
        ctx->crystals[crystal].path = args->argv[args->first_path + (int)crystal];
    }
    ok = ok && arto_mount_tree(ctx);
    char said[ARTO_LINE_BYTES];
    VerbaLinea err_msg = mmgr_line_over(said, EMBED_SIZEOF(said));
    if (ok)
    {
        ctx->mount.files = ctx->files;
        ctx->mount.file_count = ctx->file_count;
        ctx->mount.context = ctx;
        ctx->mount.opened = arto_mount_opened;
        ctx->mount.read = arto_mount_read;
        char text[ARTO_LINE_BYTES];
        VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
        mmgr_line_put(&line, args->folder);
        mmgr_line_put(&line, ": ");
        mmgr_line_decimal(&line, ctx->file_count, 1u);
        mmgr_line_put(&line, " files of ");
        mmgr_line_decimal(&line, ctx->crystal_count, 1u);
        mmgr_line_put(&line, " crystals served, read only, until fusermount3 -u unmounts it\n");
        arto_say(0, &line);
        ok = platform_mount_served(&ctx->mount, args->folder, &err_msg);
    }
    // A worker that decodes a crystal whole runs to its end before it stops. A shard stops at its next piece
    const EmbedAtomicU32StoreCfg stop = {&ctx->stopping, 1u};
    embed_atomic_u32_store(&stop);
    if (ctx->worker_started)
    {
        platform_worker_joined(&ctx->worker);
    }
    arto_mount_released(ctx);
    if ((ok == 0) && (mmgr_line_finish(&err_msg) != 0u))
    {
        arto_failed(args->folder, said, &error);
    }
    return ok;
}

// The milliseconds of each phase of the run on the error stream, one line each. Then the time that no phase holds,
// and the whole run, `total` nanoseconds
static void arto_phases_said(unsigned long long total)
{
    char text[ARTO_LINE_BYTES];
    VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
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

// The interrupt of the terminal. It asks the run to stop, and the run then ends through the close of the platform. The
// device thus stops before the pages of the pool go back
static void arto_interrupted(int number)
{
    (void)number;
    entry_stop_ask();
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
    // a mount serves until its system unmounts it, and its interrupt stays with the system
    if (args.mode != ARTO_MOUNT)
    {
        (void)platform_signal_handled(PLATFORM_SIGNAL_INTERRUPT, arto_interrupted);
    }
    // The budget of the run, and the pool of the device at it where the program reaches one. With no -M and no
    // device, the budget is the host's pool. A source past it thus goes into tiles
    args.memory = entry_memory_budget(args.memory);
    args.memory = (args.memory != 0ULL) ? args.memory : s_pool_bytes;
    int failed = 0;
    krep_disk_sealing(args.sealed);
    if (args.mode == ARTO_COMPRESS)
    {
        failed = arto_compress(&args) ? 0 : 1;
    }
    else if (args.mode == ARTO_DECOMPRESS)
    {
        failed = arto_decompress(&args) ? 0 : 1;
    }
    else if (args.mode == ARTO_MOUNT)
    {
        failed = arto_mount(&args) ? 0 : 1;
    }
    else if (args.mode == ARTO_SIEVE)
    {
        failed = arto_sieve(argv[args.first_path], args.member, args.axes, args.channel, args.prefer.goal,
                            args.memory / ENTRY_TILE_LANE_BYTES)
                     ? 0
                     : 1;
    }
    else
    {
        for (int at = args.first_path; at < argc; at += 1)
        {
            const int ok = (args.mode == ARTO_TEST) ? arto_test(argv[at], args.memory / ENTRY_TILE_LANE_BYTES)
                                                    : arto_list(argv[at]);
            failed |= (ok == 0) ? 1 : 0;
        }
    }
    if (args.phases != 0)
    {
        arto_phases_said(platform_clock_ns() - begun);
    }
    if (entry_stop_asked() != 0)
    {
        platform_terminal_write(1, "arto: stopped by an interrupt\n", 30u);
    }
    // A run that refuses its source early can come here while the worker still starts the device. The worker pins
    // pages of the pool, and the close frees them. This call waits for the worker, and so the close comes after it
    (void)entry_on_device();
    return failed;
}
