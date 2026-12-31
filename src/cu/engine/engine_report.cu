// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// engine_report.cu: the run's report
#include "platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "engine_internal.h"
#include "memoria_operor/memoria_operor.h"

static int entry_report_write(VerbaLinea *line, VerbaLinea *out)
{
    const int written = (mmgr_line_ok(line) && (mmgr_line_put_n(out, line->out, mmgr_line_finish(line)) == line->at));
    platform_cell_released(line->out, platform_place_g_program_owner);
    return written;
}

extern "C" int engine_ingest_print(const EngineIngestRequest *request, VerbaLinea *out)
{
    const EngineSetReport *const report = request->report;
    if ((report == EMBED_NULL) || (report->samples == EMBED_NULL))
    {
        return 0;
    }
    VerbaLinea line;
    line.capacity = entry_report_capacity(request->samples, report->reached, request->source, request->set);
    // the report's text ends with this call: a cell of the temporary tier
    line.out =
        (char *)platform_cell_taken((embed_word)line.capacity, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    line.at = 0ULL;
    if (line.out == EMBED_NULL)
    {
        return 0;
    }
    for (unsigned long long sample = 0ULL; sample < report->reached; sample += 1ULL)
    {
        const EngineSampleRecord *const record = &report->samples[sample];
        mmgr_line_put(&line, "  ");
        if (record->sealed != 0ULL)
        {
            mmgr_line_put_columns(&line, request->samples[sample], 24u);
            mmgr_line_ch(&line, ' ');
            mmgr_line_decimal(&line, record->floors, 1u);
            mmgr_line_put(&line, " floors, rebuilt from the file, voxel for voxel and pixel for pixel: ");
            mmgr_line_decimal_columns(&line, record->crystal_bytes + record->construction_bytes, 11u);
            mmgr_line_put(&line, " bytes of ");
            mmgr_line_decimal_columns(&line, record->raw_bytes, 11u);
            mmgr_line_put(&line, ", ");
            entry_percent(&line, record->crystal_bytes + record->construction_bytes, record->raw_bytes);
            mmgr_line_put(&line, ", sealed ");
            entry_signum_text(&line, &record->root);
        }
        else if (record->placed == 0ULL)
        {
            mmgr_line_put(&line, request->samples[sample]);
            mmgr_line_put(&line, ": no source for it under ");
            mmgr_line_put(&line, request->source);
            mmgr_line_put(&line, ", or its place in ");
            mmgr_line_put(&line, request->set);
            mmgr_line_put(&line, " could not be made");
        }
        else if (record->source_read == 0ULL)
        {
            mmgr_line_put(&line, request->samples[sample]);
            mmgr_line_put(&line, ": its source under ");
            mmgr_line_put(&line, request->source);
            mmgr_line_put(&line, " could not be read; nothing retained");
        }
        else if (record->crystal_written == 0ULL)
        {
            mmgr_line_put(&line, request->samples[sample]);
            mmgr_line_put(&line, ": its " ENTRY_CRYSTAL_SUFFIX " could not be written; nothing retained");
        }
        else
        {
            mmgr_line_put(&line, request->samples[sample]);
            mmgr_line_put(&line, ": the " ENTRY_CRYSTAL_SUFFIX " did not rebuild its source: ");
            mmgr_line_decimal(&line, record->voxels_differ, 1u);
            mmgr_line_put(&line, " voxels differ on the device, ");
            mmgr_line_decimal(&line, record->pixels_differ, 1u);
            mmgr_line_put(&line, " pixels off it, ");
            entry_seal_failure(&line, record);
            mmgr_line_put(&line, "; nothing retained");
        }
        mmgr_line_ch(&line, '\n');
    }
    entry_report_total(&line, report, request->count);
    return entry_report_write(&line, out);
}

extern "C" int engine_prove_print(const EngineSetRequest *request, VerbaLinea *out)
{
    const EngineSetReport *const report = request->report;
    if ((report == EMBED_NULL) || (report->samples == EMBED_NULL))
    {
        return 0;
    }
    VerbaLinea line;
    line.capacity = entry_report_capacity(request->samples, report->reached, "", request->set);
    // the report's text ends with this call: a cell of the temporary tier
    line.out =
        (char *)platform_cell_taken((embed_word)line.capacity, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    line.at = 0ULL;
    if (line.out == EMBED_NULL)
    {
        return 0;
    }
    for (unsigned long long sample = 0ULL; sample < report->reached; sample += 1ULL)
    {
        const EngineSampleRecord *const record = &report->samples[sample];
        mmgr_line_put(&line, "  ");
        if (record->sealed != 0ULL)
        {
            mmgr_line_put_columns(&line, request->samples[sample], 24u);
            mmgr_line_put(&line, " decoded from the file alone, every node of its seal verifies, root ");
            entry_signum_text(&line, &record->root);
            mmgr_line_put(&line, ": ");
            mmgr_line_decimal_columns(&line, record->crystal_bytes + record->construction_bytes, 11u);
            mmgr_line_put(&line, " bytes of ");
            mmgr_line_decimal_columns(&line, record->raw_bytes, 11u);
            mmgr_line_put(&line, ", ");
            entry_percent(&line, record->crystal_bytes + record->construction_bytes, record->raw_bytes);
        }
        else
        {
            mmgr_line_put(&line, request->samples[sample]);
            mmgr_line_put(&line, ": the " ENTRY_CRYSTAL_SUFFIX " did not verify: ");
            entry_seal_failure(&line, record);
        }
        mmgr_line_ch(&line, '\n');
    }
    entry_report_total(&line, report, request->count);
    return entry_report_write(&line, out);
}

// `source` put into `into` whole, and the bytes that the path then holds
static int source_path_written(char *into, embed_word size, const char *source)
{
    VerbaLinea line = mmgr_line_over(into, size);
    mmgr_line_put(&line, source);
    (void)mmgr_line_finish(&line);
    return (int)line.at;
}

extern "C" long engine_ingest_set(const EngineIngestRequest *request)
{
    if ((request == EMBED_NULL) || (request->error == EMBED_NULL))
    {
        return ENGINE_ERROR;
    }
    EngineError *const error = request->error;
    if (ENGINE_CHECK((request->source != EMBED_NULL) && (request->set != EMBED_NULL) &&
                         ((request->samples != EMBED_NULL) || (request->count == 0u)),
                     request, error, ENGINE_ERROR_REQUEST) == 0)
    {
        engine_error_frame(error);
        engine_error_latch(error);
        return ENGINE_ERROR;
    }
    EngineSetReport silent;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &silent, .bytes = EMBED_SIZEOF(silent), .val = 0);
    EngineSetReport *const report = (request->report != EMBED_NULL) ? request->report : &silent;
    EngineSampleRecord *const records = report->samples;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = report, .bytes = EMBED_SIZEOF(*report), .val = 0);
    report->samples = records;
    const unsigned long long began = engine_clock_microseconds();
    EngineSignum *const sample_roots =
        (EngineSignum *)platform_cell_cleared((embed_word)request->count + 1u, EMBED_SIZEOF(EngineSignum),
                                              platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    int ok = ENGINE_CHECK(sample_roots != EMBED_NULL, &sample_roots, error, ENGINE_ERROR_RESOURCE);
    for (unsigned int sample = 0u; ok && (sample < request->count); sample += 1u)
    {
        EngineSampleRecord discarded;
        EngineSampleRecord *const record = (records != EMBED_NULL) ? &records[sample] : &discarded;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = record, .bytes = EMBED_SIZEOF(*record), .val = 0);
        report->reached = sample + 1ULL;
        char source_path[ENTRY_PATH_CAPACITY];
        char iapx_path[ENTRY_PATH_CAPACITY];
        const int archived = entry_is_file(request->source);
        const int placed = archived ? (source_path_written(source_path, EMBED_SIZEOF(source_path), request->source) > 0)
                                    : engine_source_find(request->source, request->samples[sample], source_path,
                                                         EMBED_SIZEOF(source_path));
        unsigned int made = 0u;
        ok = ENGINE_CHECK(placed != 0, request->samples[sample], error, ENGINE_ERROR_REQUEST) &&
             ENGINE_CHECK(engine_sample_path(iapx_path, EMBED_SIZEOF(iapx_path), request->set, request->samples[sample],
                                             ENTRY_CRYSTAL_SUFFIX) != 0,
                          request->samples[sample], error, ENGINE_ERROR_REQUEST) &&
             ENGINE_IO(entry_directories_make(iapx_path, 0, &made) != 0, iapx_path, error);
        if (ok == 0)
        {
            entry_directories_remove(iapx_path, 0, made);
            break;
        }
        const EntryCrystalIngest ingest = {source_path,   archived ? request->samples[sample] : EMBED_NULL,
                                           request->axes, request->channel,
                                           iapx_path,     record,
                                           error,         0ULL};
        ok = entry_crystal_ingest(&ingest);
        if (ok == 0)
        {
            entry_directories_remove(iapx_path, 0, made);
            break;
        }
        sample_roots[report->sealed] = record->root;
        report->sealed += 1ULL;
        report->raw_bytes += record->raw_bytes;
        // the bytes the set stores for the sample: its crystal and its construction set
        report->crystal_bytes += record->crystal_bytes + record->construction_bytes;
        // two bytes a lane
        report->voxels += record->raw_bytes / 2ULL;
    }
    ok = ok && entry_set_root(sample_roots, report->sealed, &report->set_root, error);
    platform_cell_released(sample_roots, platform_place_g_program_owner);
    report->microseconds = engine_clock_microseconds() - began;
    if ((ok == 0) || (report->sealed != request->count))
    {
        engine_error_frame(error);
        engine_error_latch(error);
        return ENGINE_ERROR;
    }
    return 0L;
}

extern "C" long engine_iapx_prove_set(const EngineSetRequest *request)
{
    if ((request == EMBED_NULL) || (request->error == EMBED_NULL))
    {
        return ENGINE_ERROR;
    }
    EngineError *const error = request->error;
    if (ENGINE_CHECK((request->set != EMBED_NULL) && ((request->samples != EMBED_NULL) || (request->count == 0u)),
                     request, error, ENGINE_ERROR_REQUEST) == 0)
    {
        engine_error_frame(error);
        engine_error_latch(error);
        return ENGINE_ERROR;
    }
    EngineSetReport silent;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &silent, .bytes = EMBED_SIZEOF(silent), .val = 0);
    EngineSetReport *const report = (request->report != EMBED_NULL) ? request->report : &silent;
    EngineSampleRecord *const records = report->samples;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = report, .bytes = EMBED_SIZEOF(*report), .val = 0);
    report->samples = records;
    const unsigned long long began = engine_clock_microseconds();
    EngineSignum *const sample_roots =
        (EngineSignum *)platform_cell_cleared((embed_word)request->count + 1u, EMBED_SIZEOF(EngineSignum),
                                              platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    const int rooted = ENGINE_CHECK(sample_roots != EMBED_NULL, &sample_roots, error, ENGINE_ERROR_RESOURCE);
    for (unsigned int sample = 0u; rooted && (sample < request->count); sample += 1u)
    {
        EngineSampleRecord discarded;
        EngineSampleRecord *const record = (records != EMBED_NULL) ? &records[sample] : &discarded;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = record, .bytes = EMBED_SIZEOF(*record), .val = 0);
        report->reached = sample + 1ULL;
        char iapx_path[ENTRY_PATH_CAPACITY];
        EngineStream file;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &file, .bytes = EMBED_SIZEOF(file), .val = 0);
        EngineSideBytes side;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &side, .bytes = EMBED_SIZEOF(side), .val = 0);
        EngineSeal seal;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &seal, .bytes = EMBED_SIZEOF(seal), .val = 0);
        char construction[ENTRY_PATH_CAPACITY];
        const KrepCrystalRequest read = {iapx_path, &file, &seal, error};
        const int ok = ENGINE_CHECK(engine_sample_path(iapx_path, EMBED_SIZEOF(iapx_path), request->set,
                                                       request->samples[sample], ENTRY_CRYSTAL_SUFFIX) != 0,
                                    request->samples[sample], error, ENGINE_ERROR_REQUEST) &&
                       krep_crystal_read(&read) &&
                       ((file.leaves == 0ULL) ||
                        (ENGINE_CHECK(krep_construction_path(construction, EMBED_SIZEOF(construction), iapx_path) != 0,
                                      iapx_path, error, ENGINE_ERROR_REQUEST) &&
                         (krep_construction_read(construction, file.leaves, &side, error) != 0))) &&
                       entry_crystal_verify(&file, &side, &seal, EMBED_NULL, EMBED_NULL, record, error);
        const unsigned long long lanes = entry_lanes(file.extent);
        record->placed = 1ULL;
        record->crystal_bytes = krep_crystal_bytes(&file, EMBED_NULL);
        record->construction_bytes = krep_construction_bytes(&side);
        record->raw_bytes = lanes * 2ULL;
        krep_crystal_release(&file);
        krep_side_release(&side);
        krep_seal_release(&seal);
        if (ok == 0)
        {
            continue;
        }
        record->sealed = 1ULL;
        sample_roots[report->sealed] = record->root;
        report->sealed += 1ULL;
        report->raw_bytes += record->raw_bytes;
        // the bytes the set stores for the sample: its crystal and its construction set
        report->crystal_bytes += record->crystal_bytes + record->construction_bytes;
        report->voxels += lanes;
    }
    const int sealed = rooted && entry_set_root(sample_roots, report->sealed, &report->set_root, error);
    platform_cell_released(sample_roots, platform_place_g_program_owner);
    report->microseconds = engine_clock_microseconds() - began;
    if ((sealed == 0) || (report->sealed != request->count))
    {
        engine_error_frame(error);
        engine_error_latch(error);
        return ENGINE_ERROR;
    }
    return 0L;
}

// The line that says a sample's crystal did not load, and why its seal failed
static void entry_load_failure(const char *sample, const EngineSampleRecord *record)
{
    VerbaLinea line;
    line.capacity = ENTRY_ROW_TEXT + EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = sample, .cap = ENTRY_PATH_CAPACITY);
    line.out =
        (char *)platform_cell_taken((embed_word)line.capacity, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    line.at = 0ULL;
    if (line.out == EMBED_NULL)
    {
        return;
    }
    mmgr_line_put(&line, "  ");
    mmgr_line_put(&line, sample);
    mmgr_line_put(&line, ": the " ENTRY_CRYSTAL_SUFFIX " did not load: ");
    entry_seal_failure(&line, record);
    mmgr_line_ch(&line, '\n');
    if (mmgr_line_ok(&line))
    {
        platform_terminal_write(1, line.out, mmgr_line_finish(&line));
    }
    platform_cell_released(line.out, platform_place_g_program_owner);
}

// A sample's crystal read, checked against its seal and rebuilt to its lanes (entry_crystal_loaded), named by its set
// and its sample
static long entry_crystal_load(const char *set, const char *sample, EngineStream *head, unsigned short **volume,
                               EngineSignum *root, EngineSideBytes *side, EngineError *error)
{
    if (error == EMBED_NULL)
    {
        return ENGINE_ERROR;
    }
    if (ENGINE_CHECK((head != EMBED_NULL) && (volume != EMBED_NULL) && (root != EMBED_NULL), &volume, error,
                     ENGINE_ERROR_REQUEST) == 0)
    {
        engine_error_frame(error);
        engine_error_latch(error);
        return ENGINE_ERROR;
    }
    *volume = EMBED_NULL;
    char iapx_path[ENTRY_PATH_CAPACITY];
    EngineSampleRecord record;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &record, .bytes = EMBED_SIZEOF(record), .val = 0);
    const int named =
        ENGINE_CHECK(engine_sample_path(iapx_path, EMBED_SIZEOF(iapx_path), set, sample, ENTRY_CRYSTAL_SUFFIX) != 0,
                     sample, error, ENGINE_ERROR_REQUEST);
    if ((named == 0) || (entry_crystal_loaded(iapx_path, head, volume, root, side, &record, error) == 0))
    {
        entry_load_failure(sample, &record);
        engine_error_frame(error);
        engine_error_latch(error);
        return ENGINE_ERROR;
    }
    return 0L;
}

extern "C" long engine_iapx_load(const char *set, const char *sample, unsigned long long extent[4],
                                 unsigned short **volume, EngineSignum *root, EngineSideBytes *side, EngineError *error)
{
    if (error == EMBED_NULL)
    {
        return ENGINE_ERROR;
    }
    if (ENGINE_CHECK(extent != EMBED_NULL, &extent, error, ENGINE_ERROR_REQUEST) == 0)
    {
        engine_error_frame(error);
        engine_error_latch(error);
        return ENGINE_ERROR;
    }
    EngineStream head;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &head, .bytes = EMBED_SIZEOF(head), .val = 0);
    const long loaded = entry_crystal_load(set, sample, &head, volume, root, side, error);
    if (loaded == 0L)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = extent, .src = head.extent, .bytes = EMBED_SIZEOF(head.extent));
    }
    return loaded;
}

extern "C" long engine_view_open(const char *set, const char *sample, EngineView *view, EngineError *error)
{
    if ((error == EMBED_NULL) || (view == EMBED_NULL))
    {
        return ENGINE_ERROR;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = view, .bytes = EMBED_SIZEOF(*view), .val = 0);
    char iapx_path[ENTRY_PATH_CAPACITY];
    EngineSampleRecord record;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &record, .bytes = EMBED_SIZEOF(record), .val = 0);
    int loaded = 0;
    const int named =
        ENGINE_CHECK(engine_sample_path(iapx_path, EMBED_SIZEOF(iapx_path), set, sample, ENTRY_CRYSTAL_SUFFIX) != 0,
                     sample, error, ENGINE_ERROR_REQUEST);
    const int ok = named && entry_view_opened(iapx_path, view, &record, &loaded, error);
    if (ok == 0)
    {
        if (loaded == 0)
        {
            entry_load_failure(sample, &record);
        }
        engine_error_frame(error);
        engine_error_latch(error);
        return ENGINE_ERROR;
    }
    return 0L;
}

extern "C" long engine_parent_write(const char *set, const char *sample, const char *folder, EngineError *error)
{
    if (error == EMBED_NULL)
    {
        return ENGINE_ERROR;
    }
    EngineView view;
    int ok = ENGINE_CHECK(folder != EMBED_NULL, &folder, error, ENGINE_ERROR_REQUEST) &&
             (engine_view_open(set, sample, &view, error) == 0L);
    if (ok == 0)
    {
        return ENGINE_ERROR;
    }
    ok = entry_parent_filed(&view, folder, EMBED_NULL, error);
    engine_view_release(&view);
    if (ok == 0)
    {
        engine_error_frame(error);
        engine_error_latch(error);
        return ENGINE_ERROR;
    }
    return 0L;
}
