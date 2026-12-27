// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// qry_crystal.c: the .qry of a finished run, stored as the crystal of the engine, .kcr, and read back out of it
// (qry_run.sh). The bytes of the .qry are the lanes of one axis. The engine lifts, codes and seals them as it does any
// sample (engine_ingest_set). It checks every sample against its seal, and against the bytes that it came from, before
// the call returns. This file then loads each again, and checks it against the .qry byte for byte. It lets nothing go
// before every one matched.
//
// - `qry_crystal write <run .qry> <set folder>`: the bytes of the .qry, QRY_CRYSTAL_PART at a time. Each is the sample
//   `part<n>` of the set, at `<set folder>/part<n>/part<n>.kcr`.
// - `qry_crystal read <set folder> <run .qry>`: the samples of the set, loaded in order, with their bytes joined into
//   the .qry.
//
// The lift runs on the device. Exit 0 where it ran and every sample matched, and 1 where it did not. Exit 2 where the
// words are none of the above
#include "../../../../../includes/base/error_frame/error_note.h"
#include "../../../../../includes/platform/platform.h"
#include "../../../engine/engine.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// the max bytes of the .qry that one sample takes, which bounds what the device stores while it lifts one. That is two
// bytes for each lane and four for each coefficient, with the blocks of the tower beside them
#define QRY_CRYSTAL_PART (256ULL << 20u)

// the max samples that a set holds, and the source folder inside it that the program reads the samples from, while it
// makes the set
#define QRY_CRYSTAL_PARTS 4096u
#define QRY_CRYSTAL_SOURCE "source"

static void qry_crystal_error_printed(const char *what, const EngineError *error)
{
    EngineNote engine_note;
    engine_note_begun(&engine_note);
    mmgr_line_put(&engine_note.line, "qry_crystal: ");
    mmgr_line_put(&engine_note.line, what);
    mmgr_line_put(&engine_note.line, " (type ");
    mmgr_line_decimal_signed(&engine_note.line, (int)error->type);
    mmgr_line_put(&engine_note.line, ", module ");
    mmgr_line_decimal_signed(&engine_note.line, (int)error->module);
    mmgr_line_put(&engine_note.line, ", site ");
    mmgr_line_decimal(&engine_note.line, error->site, 1u);
    mmgr_line_put(&engine_note.line, ", status ");
    mmgr_line_decimal_signed(&engine_note.line, error->status);
    mmgr_line_put(&engine_note.line, ")");
    mmgr_line_ch(&engine_note.line, '\n');
    engine_note_written(&engine_note);
}

// `count` bytes at `bytes`, written as an .npy of unsigned bytes along one axis, at `path`. The return is 1, or 0 where
// the write failed
static int qry_crystal_npy_written(const char *path, const unsigned char *bytes, unsigned long long count)
{
    char header[160];
    VerbaLinea formed_line_1 = mmgr_line_over(header, EMBED_SIZEOF(header));
    mmgr_line_put(&formed_line_1, "{'descr': '|u1', 'fortran_order': False, 'shape': (");
    mmgr_line_decimal(&formed_line_1, count, 1u);
    mmgr_line_put(&formed_line_1, ",), }");
    (void)mmgr_line_finish(&formed_line_1);
    int length = (int)formed_line_1.at;
    // the call pads the header with spaces to a line end that leaves the data on a 64 byte boundary, as the format
    // requires
    while (((10 + length + 1) % 64) != 0)
    {
        header[length] = ' ';
        length += 1;
    }
    header[length] = '\n';
    length += 1;
    const unsigned char lead[10] = {
        0x93u, 'N', 'U', 'M', 'P', 'Y', 1u, 0u, (unsigned char)(length & 0xff), (unsigned char)((length >> 8) & 0xff)};
    PlatformFile *const file = platform_file_open(path, "wb");
    if (file == EMBED_NULL)
    {
        return 0;
    }
    // the header and the count are each below the room that the call writes them from, and widen to the sizes that
    // fwrite takes
    int written = (platform_file_write_items(lead, 1u, EMBED_SIZEOF(lead), file) == EMBED_SIZEOF(lead)) &&
                  (platform_file_write_items(header, 1u, (embed_word)length, file) == (embed_word)length) &&
                  (platform_file_write_items(bytes, 1u, (embed_word)count, file) == (embed_word)count);
    written = (platform_file_close(file) == 0) && written;
    return written;
}

static int qry_crystal_written(const char *qry, const char *set)
{
    PlatformFile *const file = platform_file_open(qry, "rb");
    // the part's bytes end with this call: a cell of the temporary tier
    unsigned char *const bytes = (unsigned char *)platform_cell_taken(
        (embed_word)QRY_CRYSTAL_PART, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    char source[1024];
    {
        VerbaLinea buffer_line = mmgr_line_over(source, EMBED_SIZEOF(source));
        mmgr_line_put(&buffer_line, set);
        mmgr_line_put(&buffer_line, "/");
        mmgr_line_put(&buffer_line, QRY_CRYSTAL_SOURCE);
        (void)mmgr_line_finish(&buffer_line);
    }
    if ((file == EMBED_NULL) || (bytes == EMBED_NULL) || !engine_directories_make(source, 1))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "qry_crystal: ");
            mmgr_line_put(&engine_note.line, qry);
            mmgr_line_put(&engine_note.line, " could not be read, or ");
            mmgr_line_put(&engine_note.line, source);
            mmgr_line_put(&engine_note.line, " made");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        platform_cell_released(bytes, platform_place_g_program_owner);
        if (file != EMBED_NULL)
        {
            platform_file_close(file);
        }
        return 0;
    }
    // every part written as a sample's source
    static char s_names[QRY_CRYSTAL_PARTS][16];
    static char *s_named[QRY_CRYSTAL_PARTS];
    static unsigned long long s_sizes[QRY_CRYSTAL_PARTS];
    unsigned int parts = 0u;
    unsigned long long total = 0ULL;
    int whole = 1;
    while (whole && (parts < QRY_CRYSTAL_PARTS))
    {
        const embed_word read = platform_file_read_items(bytes, 1u, (embed_word)QRY_CRYSTAL_PART, file);
        if (read == 0u)
        {
            break;
        }
        {
            VerbaLinea buffer_line = mmgr_line_over(s_names[parts], EMBED_SIZEOF(s_names[parts]));
            mmgr_line_put(&buffer_line, "part");
            mmgr_line_decimal(&buffer_line, parts, 4u);
            (void)mmgr_line_finish(&buffer_line);
        }
        s_named[parts] = s_names[parts];
        s_sizes[parts] = (unsigned long long)read;
        char path[1200];
        {
            VerbaLinea buffer_line = mmgr_line_over(path, EMBED_SIZEOF(path));
            mmgr_line_put(&buffer_line, source);
            mmgr_line_put(&buffer_line, "/");
            mmgr_line_put(&buffer_line, s_names[parts]);
            mmgr_line_put(&buffer_line, ".npy");
            (void)mmgr_line_finish(&buffer_line);
        }
        whole = qry_crystal_npy_written(path, bytes, (unsigned long long)read);
        total += (unsigned long long)read;
        parts += 1u;
    }
    const int ended = platform_file_ended(file) != 0;
    platform_file_close(file);
    if (!whole || !ended || (parts == 0u))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "qry_crystal: ");
            mmgr_line_put(&engine_note.line, qry);
            mmgr_line_put(&engine_note.line, " was not written whole as samples (");
            mmgr_line_decimal(&engine_note.line, parts, 1u);
            mmgr_line_put(&engine_note.line, " parts)");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        platform_cell_released(bytes, platform_place_g_program_owner);
        return 0;
    }
    // the samples lifted, coded and sealed on the device, each read back and checked against its source by the engine
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    static EngineSampleRecord s_records[QRY_CRYSTAL_PARTS];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_records, .bytes = EMBED_SIZEOF(s_records), .val = 0);
    EngineSetReport report;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &report, .bytes = EMBED_SIZEOF(report), .val = 0);
    report.samples = s_records;
    const EngineIngestRequest ingest = {source, set, s_named, parts, "x", 0u, &error, &report};
    whole = (engine_ingest_set(&ingest) != ENGINE_ERROR);
    if (!whole)
    {
        qry_crystal_error_printed("the engine did not make the set", &error);
    }
    // each sample loaded again and checked against the .qry byte for byte
    PlatformFile *const again = whole ? platform_file_open(qry, "rb") : EMBED_NULL;
    unsigned long long differ = 0ULL;
    for (unsigned int part = 0u; whole && (part < parts); part += 1u)
    {
        const EngineSampleRecord *const record = &s_records[part];
        whole = (record->crystal_written != 0ULL) && (record->crystal_read != 0ULL) && (record->sealed != 0ULL) &&
                (record->voxels_differ == 0ULL) && (record->pixels_differ == 0ULL) && (record->roots_differ == 0ULL) &&
                (record->extent_differ == 0ULL);
        unsigned long long extent[4] = {0ULL, 0ULL, 0ULL, 0ULL};
        unsigned short *lanes = EMBED_NULL;
        EngineSignum root;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
        whole = whole && (again != EMBED_NULL) &&
                (engine_iapx_load(set, s_names[part], extent, &lanes, &root, EMBED_NULL, &error) != ENGINE_ERROR) &&
                ((extent[0] * extent[1] * extent[2] * extent[3]) == s_sizes[part]) &&
                (platform_file_read_items(bytes, 1u, (embed_word)s_sizes[part], again) == (embed_word)s_sizes[part]);
        for (unsigned long long at = 0ULL; whole && (at < s_sizes[part]); at += 1ULL)
        {
            differ += (lanes[at] != (unsigned short)bytes[at]) ? 1ULL : 0ULL;
        }
        platform_cell_released(lanes, platform_place_g_program_owner);
        if (!whole)
        {
            qry_crystal_error_printed("a sample did not match", &error);
        }
    }
    if (again != EMBED_NULL)
    {
        platform_file_close(again);
    }
    platform_cell_released(bytes, platform_place_g_program_owner);
    // the sources let go, whether the set matched or not
    for (unsigned int part = 0u; part < parts; part += 1u)
    {
        char path[1200];
        {
            VerbaLinea buffer_line = mmgr_line_over(path, EMBED_SIZEOF(path));
            mmgr_line_put(&buffer_line, source);
            mmgr_line_put(&buffer_line, "/");
            mmgr_line_put(&buffer_line, s_names[part]);
            mmgr_line_put(&buffer_line, ".npy");
            (void)mmgr_line_finish(&buffer_line);
        }
        (void)platform_file_removed(path);
    }
    platform_folder_removed(source);
    if (!whole || (differ != 0ULL))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "qry_crystal: ");
            mmgr_line_put(&engine_note.line, qry);
            mmgr_line_put(&engine_note.line, " did not match as the set ");
            mmgr_line_put(&engine_note.line, set);
            mmgr_line_put(&engine_note.line, ": ");
            mmgr_line_decimal(&engine_note.line, differ, 1u);
            mmgr_line_put(&engine_note.line, " bytes differ");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 0;
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  qry_crystal: ");
        mmgr_line_put(output_line, qry);
        mmgr_line_put(output_line, ", ");
        mmgr_line_decimal(output_line, total, 1u);
        mmgr_line_put(output_line, " bytes in ");
        mmgr_line_decimal(output_line, parts, 1u);
        mmgr_line_put(output_line, " sample(s), stored as ");
        mmgr_line_decimal(output_line, report.crystal_bytes, 1u);
        mmgr_line_put(output_line, " bytes, every byte matched");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return 1;
}

// The most cells of one part of `set`, read off the head of each part up to the first that the disk does not hold. The
// return is 1, or 0 where a head did not read
static int qry_crystal_largest(const char *set, unsigned long long *largest)
{
    *largest = 0ULL;
    for (unsigned int part = 0u; part < QRY_CRYSTAL_PARTS; part += 1u)
    {
        char name[16];
        char path[1200];
        {
            VerbaLinea buffer_line = mmgr_line_over(name, EMBED_SIZEOF(name));
            mmgr_line_put(&buffer_line, "part");
            mmgr_line_decimal(&buffer_line, part, 4u);
            (void)mmgr_line_finish(&buffer_line);
        }
        engine_sample_path(path, EMBED_SIZEOF(path), set, name, ".kcr");
        PlatformFile *const sample_file = platform_file_open(path, "rb");
        if (sample_file == EMBED_NULL)
        {
            return 1;
        }
        platform_file_close(sample_file);
        unsigned long long extent[4] = {0ULL, 0ULL, 0ULL, 0ULL};
        EngineError error;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
        if (engine_iapx_head(set, name, extent, &error) == ENGINE_ERROR)
        {
            qry_crystal_error_printed("a sample's head could not be read", &error);
            return 0;
        }
        const unsigned long long count = extent[0] * extent[1] * extent[2] * extent[3];
        *largest = (count > *largest) ? count : *largest;
    }
    return 1;
}

static int qry_crystal_read(const char *set, const char *qry)
{
    PlatformFile *const file = platform_file_open(qry, "wb");
    if (file == EMBED_NULL)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "qry_crystal: ");
            mmgr_line_put(&engine_note.line, qry);
            mmgr_line_put(&engine_note.line, " could not be written");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 0;
    }
    unsigned int parts = 0u;
    unsigned long long total = 0ULL;
    // The most cells of one part, counted first off the heads, then one cell taken at that count for every part. It
    // goes back before this call returns: a cell of the temporary tier
    unsigned long long largest = 0ULL;
    int whole = qry_crystal_largest(set, &largest);
    unsigned char *const bytes = whole ? (unsigned char *)platform_cell_taken(
                                             largest + 1ULL, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
                                       : EMBED_NULL;
    whole = whole && (bytes != EMBED_NULL);
    for (; whole && (parts < QRY_CRYSTAL_PARTS); parts += 1u)
    {
        char name[16];
        char path[1200];
        {
            VerbaLinea buffer_line = mmgr_line_over(name, EMBED_SIZEOF(name));
            mmgr_line_put(&buffer_line, "part");
            mmgr_line_decimal(&buffer_line, parts, 4u);
            (void)mmgr_line_finish(&buffer_line);
        }
        engine_sample_path(path, EMBED_SIZEOF(path), set, name, ".kcr");
        PlatformFile *const sample_file = platform_file_open(path, "rb");
        if (sample_file == EMBED_NULL)
        {
            break;
        }
        platform_file_close(sample_file);
        unsigned long long extent[4] = {0ULL, 0ULL, 0ULL, 0ULL};
        unsigned short *lanes = EMBED_NULL;
        EngineSignum root;
        EngineError error;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
        whole = (engine_iapx_load(set, name, extent, &lanes, &root, EMBED_NULL, &error) != ENGINE_ERROR);
        const unsigned long long count = extent[0] * extent[1] * extent[2] * extent[3];
        // a part that holds more cells than its head gave is no part that the cell can hold
        whole = whole && (count <= largest);
        for (unsigned long long at = 0ULL; whole && (at < count); at += 1ULL)
        {
            // a lane of an unsigned byte represents that byte
            bytes[at] = (unsigned char)lanes[at];
        }
        whole = whole && (platform_file_write_items(bytes, 1u, (embed_word)count, file) == (embed_word)count);
        total += whole ? count : 0ULL;
        platform_cell_released(lanes, platform_place_g_program_owner);
        if (!whole)
        {
            qry_crystal_error_printed("a sample could not be loaded", &error);
        }
    }
    platform_cell_released(bytes, platform_place_g_program_owner);
    whole = (platform_file_close(file) == 0) && whole && (parts != 0u);
    if (!whole)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "qry_crystal: ");
            mmgr_line_put(&engine_note.line, qry);
            mmgr_line_put(&engine_note.line, " was not read whole out of ");
            mmgr_line_put(&engine_note.line, set);
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        (void)platform_file_removed(qry);
        return 0;
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  qry_crystal: ");
        mmgr_line_put(output_line, qry);
        mmgr_line_put(output_line, ", ");
        mmgr_line_decimal(output_line, total, 1u);
        mmgr_line_put(output_line, " bytes out of ");
        mmgr_line_decimal(output_line, parts, 1u);
        mmgr_line_put(output_line, " sample(s) of ");
        mmgr_line_put(output_line, set);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return 1;
}

int program_main(int count, char **words)
{
    if ((count == 4) && (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = words[1], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                    .other = "write", .ci = EMBED_FALSE)))
    {
        return qry_crystal_written(words[2], words[3]) ? 0 : 1;
    }
    if ((count == 4) && (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = words[1], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                    .other = "read", .ci = EMBED_FALSE)))
    {
        return qry_crystal_read(words[2], words[3]) ? 0 : 1;
    }
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "qry_crystal write <run .qry> <set folder> | read <set folder> <run .qry>");
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
    }
    return 2;
}
