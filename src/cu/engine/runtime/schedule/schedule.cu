// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
#include "base/error_frame/error_note.h"
#include "file_defs/qry/writer/qry_member.h"
#include "platform/platform.h"
#include "platform/platform_device.h"
#include "memoria_operor/memoria_operor.h"
#include "schedule.h"

#include "../../engine.h"

// the bytes of the program of stages at max, a text of the movable tier
#define SCHEDULE_PROGRAM_BYTES (1ULL << 28u)

#define SCHEDULE_CHECK(condition_, evacaddr_, error_, type_)                                                           \
    engine_error_check((condition_), (type_), ENGINE_MODULE_SCHEDULE, (unsigned int)__LINE__,                          \
                       (const void *)(evacaddr_), (error_))

long schedule_program(const ScheduleRequest *request)
{
    PlatformDeviceFacts facts;
    unsigned long long free_bytes = 0ULL;
    const int named = (request->path != EMBED_NULL) && (request->set != EMBED_NULL) && (request->names != EMBED_NULL) &&
                      (request->scheme != EMBED_NULL) && (request->budget != 0ULL);
    if (!SCHEDULE_CHECK(named, request, request->error, ENGINE_ERROR_REQUEST) ||
        !SCHEDULE_CHECK(platform_device_facts_read(&facts) && platform_device_free_read(&free_bytes), &facts,
                        request->error, ENGINE_ERROR_RESOURCE))
    {
        return SCHEDULE_ERROR;
    }
    // The program grows over every chunk of every sample, thus it is on the movable tier. It goes whole to the run's
    // writer at the end, as the record of monolith_scheduler.c does
    PlatformText program;
    platform_text_begun(&program, SCHEDULE_PROGRAM_BYTES, platform_place_g_program_owner, PLATFORM_TIER_MOVABLE);
    VerbaLinea *const out = &program.line;
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  tower: ");
        mmgr_line_decimal(output_line, free_bytes >> 20u, 1u);
        mmgr_line_put(output_line, " MiB free of ");
        mmgr_line_decimal(output_line, facts.pool_bytes >> 20u, 1u);
        mmgr_line_put(output_line, ", scheduling against ");
        mmgr_line_decimal(output_line, request->budget >> 20u, 1u);
        mmgr_line_put(output_line, " MiB");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        mmgr_line_put(out, "{\n  \"scheme\": \"");
        mmgr_line_put(out, request->scheme);
        mmgr_line_put(out, "\",\n  \"version\": 1,\n");
    }
    {
        mmgr_line_put(out, "  \"tower\": {\"free\": ");
        mmgr_line_decimal(out, free_bytes, 1u);
        mmgr_line_put(out, ", \"total\": ");
        mmgr_line_decimal(out, facts.pool_bytes, 1u);
        mmgr_line_put(out, ", \"cap\": ");
        mmgr_line_decimal(out, request->budget, 1u);
        mmgr_line_put(out, "},\n");
    }
    {
        mmgr_line_put(out, "  \"stages\": [\n");
    }
    unsigned int written = 0u;
    for (unsigned int at = 0u; at < request->count; at += 1u)
    {
        unsigned long long head[4] = {0ULL, 0ULL, 0ULL, 0ULL};
        EngineError error;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
        if (engine_iapx_head(request->set, request->names[at], head, &error) != 0L)
        {
            {
                EngineNote engine_note;
                engine_note_begun(&engine_note);
                mmgr_line_put(&engine_note.line, "  ");
                mmgr_line_put(&engine_note.line, request->names[at]);
                mmgr_line_put(&engine_note.line, ": no .iapx in ");
                mmgr_line_put(&engine_note.line, request->set);
                mmgr_line_put(&engine_note.line, "; not scheduled");
                mmgr_line_ch(&engine_note.line, '\n');
                engine_note_written(&engine_note);
            }
            continue;
        }
        const unsigned long long frames = head[0];
        const unsigned long long voxels = head[1] * head[2] * head[3];
        const unsigned long long each =
            (voxels * 2ULL) + (voxels * ENGINE_RESIDUAL_LIMBS * EMBED_SIZEOF(unsigned int)) +
            (voxels * EMBED_SIZEOF(unsigned int)) + ((voxels + 63ULL) / 64ULL * EMBED_SIZEOF(unsigned long long));
        unsigned long long chunk_frames = (each != 0ULL) ? (request->budget / each) : 0ULL;
        if ((frames > 1ULL) &&
            !SCHEDULE_CHECK(chunk_frames >= 2ULL, &request->budget, request->error, ENGINE_ERROR_REQUEST))
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  ");
            mmgr_line_put(&engine_note.line, request->names[at]);
            mmgr_line_put(&engine_note.line, ": two frames need ");
            mmgr_line_decimal(&engine_note.line, 2ULL * each, 1u);
            mmgr_line_put(&engine_note.line, " bytes, and the budget is ");
            mmgr_line_decimal(&engine_note.line, request->budget, 1u);
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
            platform_text_ended(&program);
            return SCHEDULE_ERROR;
        }
        chunk_frames = (chunk_frames > frames) ? frames : chunk_frames;
        const unsigned long long steps = (chunk_frames > 1ULL) ? (chunk_frames - 1ULL) : 1ULL;
        const unsigned long long chunks = ((frames > 1ULL) ? (frames - 2ULL + steps) : 0ULL) / steps;
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "    ");
            mmgr_line_put_columns(output_line, request->names[at], 24u);
            mmgr_line_put(output_line, " ");
            mmgr_line_decimal(output_line, frames, 1u);
            mmgr_line_put(output_line, " frames of ");
            mmgr_line_decimal(output_line, voxels, 1u);
            mmgr_line_put(output_line, " voxels, ");
            mmgr_line_decimal(output_line, each >> 20u, 1u);
            mmgr_line_put(output_line, " MiB each, ");
            mmgr_line_decimal(output_line, chunk_frames, 1u);
            mmgr_line_put(output_line, " per chunk, ");
            mmgr_line_decimal(output_line, chunks, 1u);
            mmgr_line_put(output_line, " chunks");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        for (unsigned long long chunk = 0u; chunk < chunks; chunk += 1u)
        {
            const unsigned long long first = chunk * steps;
            unsigned long long end = first + chunk_frames;
            end = (end > frames) ? frames : end;
            {
                mmgr_line_put(out, (written != 0u) ? ",\n" : "");
                mmgr_line_put(out, "    {\"sample\": \"");
                mmgr_line_put(out, request->names[at]);
                mmgr_line_put(out, "\", \"first\": ");
                mmgr_line_decimal(out, first, 1u);
                mmgr_line_put(out, ", \"past\": ");
                mmgr_line_decimal(out, end, 1u);
                mmgr_line_put(out, ", \"bytes\": ");
                mmgr_line_decimal(out, (end - first) * each, 1u);
                mmgr_line_put(out, "}");
            }
            written += 1u;
        }
    }
    {
        mmgr_line_put(out, "\n  ]\n}\n");
    }
    const char *const bytes = platform_text_bytes(&program);
    const int filed = (mmgr_line_ok(out) != 0) && (bytes != EMBED_NULL) &&
                      (qry_member_written(request->path, bytes, platform_text_size(&program)) != 0ULL);
    platform_text_ended(&program);
    if (!SCHEDULE_CHECK(filed, request->path, request->error, ENGINE_ERROR_RESOURCE))
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "  could not write ");
        mmgr_line_put(&engine_note.line, request->path);
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
        return SCHEDULE_ERROR;
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_decimal(output_line, written, 1u);
        mmgr_line_put(output_line, " stages written to ");
        mmgr_line_put(output_line, request->path);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return (long)written;
}
