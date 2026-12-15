// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// engine_report.cu: the run's report
#include "../../../includes/platform/platform.h"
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
    if ((report == NULL) || (report->samples == NULL))
    {
        return 0;
    }
    VerbaLinea line;
    line.capacity = entry_report_capacity(request->samples, report->reached, request->source, request->set);
    line.out = (char *)platform_cell_taken((size_t)line.capacity, platform_place_g_program_owner, 0);
    line.at = 0ULL;
    if (line.out == NULL)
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
            mmgr_line_decimal_columns(&line, record->crystal_bytes, 11u);
            mmgr_line_put(&line, " bytes of ");
            mmgr_line_decimal_columns(&line, record->raw_bytes, 11u);
            mmgr_line_put(&line, ", ");
            entry_percent(&line, record->crystal_bytes, record->raw_bytes);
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
    if ((report == NULL) || (report->samples == NULL))
    {
        return 0;
    }
    VerbaLinea line;
    line.capacity = entry_report_capacity(request->samples, report->reached, "", request->set);
    line.out = (char *)platform_cell_taken((size_t)line.capacity, platform_place_g_program_owner, 0);
    line.at = 0ULL;
    if (line.out == NULL)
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
            mmgr_line_decimal_columns(&line, record->crystal_bytes, 11u);
            mmgr_line_put(&line, " bytes of ");
            mmgr_line_decimal_columns(&line, record->raw_bytes, 11u);
            mmgr_line_put(&line, ", ");
            entry_percent(&line, record->crystal_bytes, record->raw_bytes);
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

extern "C" long engine_ingest_set(const EngineIngestRequest *request)
{
    if ((request == NULL) || (request->error == NULL))
    {
        return ENGINE_ERROR;
    }
    EngineError *const error = request->error;
    if (ENGINE_CHECK((request->source != NULL) && (request->set != NULL) &&
                         ((request->samples != NULL) || (request->count == 0u)),
                     request, error, ENGINE_ERROR_REQUEST) == 0)
    {
        engine_error_frame(error);
        engine_error_latch(error);
        return ENGINE_ERROR;
    }
    EngineSetReport silent;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &silent, .bytes = sizeof(silent), .val = 0);
    EngineSetReport *const report = (request->report != NULL) ? request->report : &silent;
    EngineSampleRecord *const records = report->samples;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = report, .bytes = sizeof(*report), .val = 0);
    report->samples = records;
    const unsigned long long began = engine_clock_microseconds();
    EngineSignum *const sample_roots = (EngineSignum *)platform_cell_cleared(
        (size_t)request->count + 1u, sizeof(EngineSignum), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    int ok = ENGINE_CHECK(sample_roots != NULL, &sample_roots, error, ENGINE_ERROR_RESOURCE);
    for (unsigned int sample = 0u; ok && (sample < request->count); sample += 1u)
    {
        EngineSampleRecord discarded;
        EngineSampleRecord *const record = (records != NULL) ? &records[sample] : &discarded;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = record, .bytes = sizeof(*record), .val = 0);
        report->reached = sample + 1ULL;
        char source_path[ENTRY_PATH_CAPACITY];
        char iapx_path[ENTRY_PATH_CAPACITY];
        const int archived = entry_is_file(request->source);
        VerbaLinea formed_line_1;
        const int placed =
            archived ? ((formed_line_1 = mmgr_line_over(source_path, sizeof(source_path)),
                         mmgr_line_put(&formed_line_1, request->source), (void)mmgr_line_finish(&formed_line_1),
                         (int)formed_line_1.at) > 0)
                     : engine_source_find(request->source, request->samples[sample], source_path, sizeof(source_path));
        unsigned int made = 0u;
        ok = ENGINE_CHECK(placed != 0, request->samples[sample], error, ENGINE_ERROR_REQUEST) &&
             ENGINE_CHECK(engine_sample_path(iapx_path, sizeof(iapx_path), request->set, request->samples[sample],
                                             ENTRY_CRYSTAL_SUFFIX) != 0,
                          request->samples[sample], error, ENGINE_ERROR_REQUEST) &&
             ENGINE_IO(entry_directories_make(iapx_path, 0, &made) != 0, iapx_path, error);
        if (ok == 0)
        {
            entry_directories_remove(iapx_path, 0, made);
            break;
        }
        record->placed = 1ULL;
        EngineSideSection section;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &section, .bytes = sizeof(section), .val = 0);
        unsigned long long lane_offset = 0ULL;
        EngineParent parent;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &parent, .bytes = sizeof(parent), .val = 0);
        EngineSourceRequest source;
        source.path = source_path;
        source.member = archived ? request->samples[sample] : NULL;
        source.axes = request->axes;
        source.channel = request->channel;
        source.side = &section.side;
        source.lane_offset = &lane_offset;
        source.parent = &parent;
        source.error = error;
        unsigned long long extent[4] = {0ULL, 0ULL, 0ULL, 0ULL};
        unsigned short *host_lanes = NULL;
        ok = ENGINE_CHECK(engine_source_read(&source, extent, &host_lanes) == 0L, source_path, error,
                          ENGINE_ERROR_REQUEST) &&
             entry_side_pack(&section, error);
        section.side.lane_offset = lane_offset;
        source.side = NULL;
        record->source_read = ok ? 1ULL : 0ULL;
        const unsigned long long lanes = ok ? entry_lanes(extent) : 0ULL;
        ok = ok && ENGINE_CHECK(lanes != 0ULL, extent, error, ENGINE_ERROR_REQUEST);

        EngineStream written;
        unsigned int floors = 0u;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &written, .bytes = sizeof(written), .val = 0);
        EngineSeal seal;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &seal, .bytes = sizeof(seal), .val = 0);
        ok = ok && (entry_iapx_encode(host_lanes, extent, &written, &floors, error) != 0);
        written.lane_offset = lane_offset;
        written.parent = parent;
        ok = ok && entry_seal_make(host_lanes, &written, &section, &seal, error);
        const KrepCrystalRequest write = {iapx_path, &written, &section, &seal, error};
        ok = ok && (krep_crystal_write(&write) != 0);
        record->crystal_written = ok ? 1ULL : 0ULL;

        EngineStream file;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &file, .bytes = sizeof(file), .val = 0);
        EngineSideSection back;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &back, .bytes = sizeof(back), .val = 0);
        EngineSeal back_seal;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &back_seal, .bytes = sizeof(back_seal), .val = 0);
        unsigned long long pixels_differ = 0ULL;
        unsigned short *const rebuilt = ok ? (unsigned short *)platform_cell_cleared(lanes, sizeof(unsigned short),
                                                                                     platform_place_g_program_owner, 0)
                                           : NULL;
        ok = ok && ENGINE_CHECK(rebuilt != NULL, &rebuilt, error, ENGINE_ERROR_RESOURCE);
        const KrepCrystalRequest read = {iapx_path, &file, &back, &back_seal, error};
        ok = ok && krep_crystal_read(&read) &&
             ENGINE_CHECK((EMBED_CALL(memor.cmp, MemoriaCfg, .src = file.extent, .other = extent,
                                      .bytes = sizeof(extent)) == 0) &&
                              (file.chunks == written.chunks) && (file.bits == written.bits) &&
                              (file.lane_offset == written.lane_offset) &&
                              (EMBED_CALL(memor.cmp, MemoriaCfg, .src = &file.parent, .other = &written.parent,
                                          .bytes = sizeof(file.parent)) == 0) &&
                              entry_signum_same(&back_seal.roots[ENGINE_SEAL_SAMPLE], &seal.roots[ENGINE_SEAL_SAMPLE]),
                          &file, error, ENGINE_ERROR_LOGIC) &&
             entry_crystal_verify(&file, &back, &back_seal, host_lanes, rebuilt, record, error) &&
             ENGINE_CHECK(entry_side_same(&back.side, &section.side), &back, error, ENGINE_ERROR_LOGIC);
        krep_crystal_release(&file);
        krep_side_release(&back);
        krep_seal_release(&back_seal);
        // The crystal read back from disk and rebuilt, against the lanes the source gave. The code counts the pixels
        // only where the two are not one block of bytes
        if (ok && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = host_lanes, .other = rebuilt,
                              .bytes = (size_t)lanes * sizeof(unsigned short)) != 0))
        {
            for (size_t pixel = 0u; pixel < (size_t)lanes; pixel += 1u)
            {
                pixels_differ += (host_lanes[pixel] != rebuilt[pixel]) ? 1ULL : 0ULL;
            }
        }
        ok = ok && ENGINE_CHECK(pixels_differ == 0ULL, &pixels_differ, error, ENGINE_ERROR_LOGIC);
        // Where the parent's format has a bridge, the ingest writes the parent again from the crystal read back. Each
        // member's bytes and CRC-32 must be the source's. A crystal stays only where its parent comes back byte for byte
        if (ok && entry_parent_bridged(&written.parent))
        {
            const unsigned long long element_bytes = KREP_PARENT_ELEMENT_BYTES(written.parent.element);
            unsigned char *const elements = (unsigned char *)platform_cell_taken(
                (size_t)(lanes * element_bytes) + 1u, platform_place_g_program_owner, 0);
            ok = ENGINE_CHECK(elements != NULL, &elements, error, ENGINE_ERROR_RESOURCE) &&
                 entry_parent_elements(rebuilt, &written, elements, lanes * element_bytes, error) &&
                 entry_parent_members(&written.parent, &section.side, elements, lanes, NULL, NULL, error);
            record->parent_members = ok ? section.side.leaves : 0ULL;
            platform_cell_released(elements, platform_place_g_program_owner);
        }
        platform_cell_released(host_lanes, platform_place_g_program_owner);
        platform_cell_released(rebuilt, platform_place_g_program_owner);
        record->floors = floors;
        record->crystal_bytes = krep_crystal_bytes(&written, &section, &seal);
        record->raw_bytes = lanes * 2ULL;
        record->root = seal.roots[ENGINE_SEAL_SAMPLE];
        record->pixels_differ = pixels_differ;
        krep_side_release(&section);
        krep_seal_release(&seal);
        if (ok == 0)
        {
            (void)platform_file_removed(iapx_path);
            entry_directories_remove(iapx_path, 0, made);
            break;
        }
        record->sealed = 1ULL;
        sample_roots[report->sealed] = record->root;
        report->sealed += 1ULL;
        report->raw_bytes += record->raw_bytes;
        report->crystal_bytes += record->crystal_bytes;
        report->voxels += lanes;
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
    if ((request == NULL) || (request->error == NULL))
    {
        return ENGINE_ERROR;
    }
    EngineError *const error = request->error;
    if (ENGINE_CHECK((request->set != NULL) && ((request->samples != NULL) || (request->count == 0u)), request, error,
                     ENGINE_ERROR_REQUEST) == 0)
    {
        engine_error_frame(error);
        engine_error_latch(error);
        return ENGINE_ERROR;
    }
    EngineSetReport silent;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &silent, .bytes = sizeof(silent), .val = 0);
    EngineSetReport *const report = (request->report != NULL) ? request->report : &silent;
    EngineSampleRecord *const records = report->samples;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = report, .bytes = sizeof(*report), .val = 0);
    report->samples = records;
    const unsigned long long began = engine_clock_microseconds();
    EngineSignum *const sample_roots = (EngineSignum *)platform_cell_cleared(
        (size_t)request->count + 1u, sizeof(EngineSignum), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    const int rooted = ENGINE_CHECK(sample_roots != NULL, &sample_roots, error, ENGINE_ERROR_RESOURCE);
    for (unsigned int sample = 0u; rooted && (sample < request->count); sample += 1u)
    {
        EngineSampleRecord discarded;
        EngineSampleRecord *const record = (records != NULL) ? &records[sample] : &discarded;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = record, .bytes = sizeof(*record), .val = 0);
        report->reached = sample + 1ULL;
        char iapx_path[ENTRY_PATH_CAPACITY];
        EngineStream file;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &file, .bytes = sizeof(file), .val = 0);
        EngineSideSection section;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &section, .bytes = sizeof(section), .val = 0);
        EngineSeal seal;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &seal, .bytes = sizeof(seal), .val = 0);
        const KrepCrystalRequest read = {iapx_path, &file, &section, &seal, error};
        const int ok = ENGINE_CHECK(engine_sample_path(iapx_path, sizeof(iapx_path), request->set,
                                                       request->samples[sample], ENTRY_CRYSTAL_SUFFIX) != 0,
                                    request->samples[sample], error, ENGINE_ERROR_REQUEST) &&
                       krep_crystal_read(&read) &&
                       entry_crystal_verify(&file, &section, &seal, NULL, NULL, record, error);
        const unsigned long long lanes = entry_lanes(file.extent);
        record->placed = 1ULL;
        record->crystal_bytes = krep_crystal_bytes(&file, &section, &seal);
        record->raw_bytes = lanes * 2ULL;
        krep_crystal_release(&file);
        krep_side_release(&section);
        krep_seal_release(&seal);
        if (ok == 0)
        {
            continue;
        }
        record->sealed = 1ULL;
        sample_roots[report->sealed] = record->root;
        report->sealed += 1ULL;
        report->raw_bytes += record->raw_bytes;
        report->crystal_bytes += record->crystal_bytes;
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

extern "C" void engine_side_release(EngineSideBytes *side)
{
    EngineSideSection section;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &section, .bytes = sizeof(section), .val = 0);
    section.side = *side;
    krep_side_release(&section);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = side, .bytes = sizeof(*side), .val = 0);
}

// A sample's crystal read, checked against its seal and rebuilt to its lanes. `head` takes the crystal's head words: its
// extent, its stream's counts, its lane offset and its parent, with no stream. The load and the view share it
static long entry_crystal_load(const char *set, const char *sample, EngineStream *head, unsigned short **volume,
                               EngineSignum *root, EngineSideBytes *side, EngineError *error)
{
    if (error == NULL)
    {
        return ENGINE_ERROR;
    }
    if (ENGINE_CHECK((head != NULL) && (volume != NULL) && (root != NULL), &volume, error, ENGINE_ERROR_REQUEST) == 0)
    {
        engine_error_frame(error);
        engine_error_latch(error);
        return ENGINE_ERROR;
    }
    *volume = NULL;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = root, .bytes = sizeof(*root), .val = 0);
    char iapx_path[ENTRY_PATH_CAPACITY];
    EngineStream file;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &file, .bytes = sizeof(file), .val = 0);
    EngineSideSection section;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &section, .bytes = sizeof(section), .val = 0);
    EngineSeal seal;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &seal, .bytes = sizeof(seal), .val = 0);
    EngineSampleRecord record;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &record, .bytes = sizeof(record), .val = 0);
    const KrepCrystalRequest read = {iapx_path, &file, &section, &seal, error};
    int ok = ENGINE_CHECK(engine_sample_path(iapx_path, sizeof(iapx_path), set, sample, ENTRY_CRYSTAL_SUFFIX) != 0,
                          sample, error, ENGINE_ERROR_REQUEST) &&
             krep_crystal_read(&read);
    const unsigned long long lanes = ok ? entry_lanes(file.extent) : 0ULL;
    unsigned short *const rebuilt = ok ? (unsigned short *)platform_cell_taken((size_t)lanes * sizeof(unsigned short),
                                                                               platform_place_g_program_owner, 0)
                                       : NULL;
    ok = ok && ENGINE_CHECK(rebuilt != NULL, &rebuilt, error, ENGINE_ERROR_RESOURCE) &&
         entry_crystal_verify(&file, &section, &seal, NULL, rebuilt, &record, error);
    krep_crystal_release(&file);
    krep_seal_release(&seal);
    if (ok == 0)
    {
        platform_cell_released(rebuilt, platform_place_g_program_owner);
        krep_side_release(&section);
        VerbaLinea line;
        line.capacity =
            ENTRY_ROW_TEXT + EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = sample, .cap = ENTRY_PATH_CAPACITY);
        line.out =
            (char *)platform_cell_taken((size_t)line.capacity, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        line.at = 0ULL;
        if (line.out != NULL)
        {
            mmgr_line_put(&line, "  ");
            mmgr_line_put(&line, sample);
            mmgr_line_put(&line, ": the " ENTRY_CRYSTAL_SUFFIX " did not load: ");
            entry_seal_failure(&line, &record);
            mmgr_line_ch(&line, '\n');
            if (mmgr_line_ok(&line))
            {
                platform_terminal_write(1, line.out, mmgr_line_finish(&line));
            }
            platform_cell_released(line.out, platform_place_g_program_owner);
        }
        engine_error_frame(error);
        engine_error_latch(error);
        return ENGINE_ERROR;
    }
    *head = file;
    *volume = rebuilt;
    *root = record.root;
    if (side != NULL)
    {
        *side = section.side;
        side->lane_offset = file.lane_offset;
        platform_cell_released(section.packed, platform_place_g_program_owner);
    }
    else
    {
        krep_side_release(&section);
    }
    return 0L;
}

extern "C" long engine_iapx_load(const char *set, const char *sample, unsigned long long extent[4],
                                 unsigned short **volume, EngineSignum *root, EngineSideBytes *side, EngineError *error)
{
    if (error == NULL)
    {
        return ENGINE_ERROR;
    }
    if (ENGINE_CHECK(extent != NULL, &extent, error, ENGINE_ERROR_REQUEST) == 0)
    {
        engine_error_frame(error);
        engine_error_latch(error);
        return ENGINE_ERROR;
    }
    EngineStream head;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &head, .bytes = sizeof(head), .val = 0);
    const long loaded = entry_crystal_load(set, sample, &head, volume, root, side, error);
    if (loaded == 0L)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = extent, .src = head.extent, .bytes = sizeof(head.extent));
    }
    return loaded;
}

extern "C" void engine_view_release(EngineView *view)
{
    if (view == NULL)
    {
        return;
    }
    platform_cell_released(view->elements, platform_place_g_program_owner);
    engine_side_release(&view->side);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = view, .bytes = sizeof(*view), .val = 0);
}

extern "C" long engine_view_open(const char *set, const char *sample, EngineView *view, EngineError *error)
{
    if ((error == NULL) || (view == NULL))
    {
        return ENGINE_ERROR;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = view, .bytes = sizeof(*view), .val = 0);
    EngineStream head;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &head, .bytes = sizeof(head), .val = 0);
    unsigned short *lanes = NULL;
    int placed[4];
    int ok = (entry_crystal_load(set, sample, &head, &lanes, &view->root, &view->side, error) == 0L) &&
             entry_parent_shape(&head, &view->rank, view->sizes, view->axes, placed, error);
    view->parent = head.parent;
    view->element_bytes = KREP_PARENT_ELEMENT_BYTES(head.parent.element);
    view->element_type = (EngineElementType)KREP_PARENT_ELEMENT_TYPE(head.parent.element);
    view->count = ok ? entry_lanes(head.extent) : 0ULL;
    const unsigned long long bytes = view->count * view->element_bytes;
    view->elements =
        ok ? (unsigned char *)platform_cell_taken((size_t)bytes + 1u, platform_place_g_program_owner, 0) : NULL;
    ok = ok && ENGINE_CHECK(view->elements != NULL, &view->elements, error, ENGINE_ERROR_RESOURCE) &&
         entry_parent_elements(lanes, &head, view->elements, bytes, error);
    platform_cell_released(lanes, platform_place_g_program_owner);
    if (ok == 0)
    {
        engine_view_release(view);
        engine_error_frame(error);
        engine_error_latch(error);
        return ENGINE_ERROR;
    }
    return 0L;
}

typedef struct
{
    const char *folder;
    EngineError *error;
} EntryParentFolder;

// 1 where a member's name stays under the folder. No name from a crystal may write outside it. The call thus refuses a
// name that starts at a root or a drive, or that has a part ".."
static int entry_member_name_kept(const char *name, unsigned long long length)
{
    int kept = (length != 0ULL) && (name[0] != '/') && (name[0] != '\\');
    unsigned long long part = 0ULL;
    for (unsigned long long at = 0ULL; kept && (at <= length); at += 1ULL)
    {
        const int end = (at == length) || (name[at] == '/') || (name[at] == '\\');
        kept = (at == length) || ((name[at] != ':') && (name[at] != '\0'));
        kept = kept && !(end && ((at - part) == 2ULL) && (name[part] == '.') && (name[part + 1ULL] == '.'));
        part = end ? (at + 1ULL) : part;
    }
    return kept;
}

static int entry_member_filed(void *context, const char *name, unsigned long long name_length,
                              const unsigned char *bytes, unsigned long long count)
{
    const EntryParentFolder *const folder = (const EntryParentFolder *)context;
    char path[ENTRY_PATH_CAPACITY];
    VerbaLinea line = mmgr_line_over(path, sizeof(path));
    mmgr_line_put(&line, folder->folder);
    mmgr_line_ch(&line, '/');
    for (unsigned long long at = 0ULL; at < name_length; at += 1ULL)
    {
        mmgr_line_ch(&line, name[at]);
    }
    const int formed = mmgr_line_ok(&line);
    (void)mmgr_line_finish(&line);
    unsigned int made = 0u;
    return ENGINE_CHECK(entry_member_name_kept(name, name_length) && formed, name, folder->error,
                        ENGINE_ERROR_REQUEST) &&
           ENGINE_IO(entry_directories_make(path, 0, &made) != 0, path, folder->error) &&
           ENGINE_IO(platform_file_written(path, bytes, count) != 0, path, folder->error);
}

extern "C" long engine_parent_write(const char *set, const char *sample, const char *folder, EngineError *error)
{
    if (error == NULL)
    {
        return ENGINE_ERROR;
    }
    EngineView view;
    int ok = ENGINE_CHECK(folder != NULL, &folder, error, ENGINE_ERROR_REQUEST) &&
             (engine_view_open(set, sample, &view, error) == 0L);
    if (ok == 0)
    {
        return ENGINE_ERROR;
    }
    EntryParentFolder filed = {folder, error};
    ok = entry_parent_members(&view.parent, &view.side, view.elements, view.count, entry_member_filed, &filed, error);
    engine_view_release(&view);
    if (ok == 0)
    {
        engine_error_frame(error);
        engine_error_latch(error);
        return ENGINE_ERROR;
    }
    return 0L;
}
