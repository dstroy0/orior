// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
#include "platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "flatten.h"
#include "memoria_operor/memoria_operor.h"

#include "codecs/tower/tower_device.h"
#include "compute/tessera/tessera_job.h"
#include "file_defs/krep/krep.h"
#include "../../analysis/cycle/cycle.h"
#include "../../engine.h"
#include "../max_tree/max_tree.h"

// the status of a call of the platform: 0 for success, and 1 for a refusal
#define FLATTEN_STATUS_CHECK(call_, evacaddr_, error_)                                                                 \
    engine_status_check((int)(call_), ENGINE_MODULE_FLATTEN, (unsigned int)__LINE__, (const void *)(evacaddr_),        \
                        (error_))

#define FLATTEN_CHECK(condition_, evacaddr_, error_, type_)                                                            \
    engine_error_check((condition_), (type_), ENGINE_MODULE_FLATTEN, (unsigned int)__LINE__,                           \
                       (const void *)(evacaddr_), (error_))

#define FLATTEN_IO(condition_, evacaddr_, error_)                                                                      \
    engine_io_check((condition_), ENGINE_MODULE_FLATTEN, (unsigned int)__LINE__, (const void *)(evacaddr_), (error_))

static int flatten_write_iapx(const char *path, const MaxTreeLayout *layout, char *const *names,
                              const FlattenOrders *orders, unsigned int count, const PlatformArray *magnitudes,
                              unsigned long long bodies, EngineError *error)
{
    const embed_word words = (embed_word)bodies * layout->limbs;
    // one body as the array holds it, then the same body as the file gives it back
    unsigned int *const body =
        (unsigned int *)platform_cell_taken(((2u * (embed_word)layout->limbs) + 1u) * EMBED_SIZEOF(unsigned int),
                                            platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const again = (body != EMBED_NULL) ? &body[layout->limbs] : EMBED_NULL;
    int ok = FLATTEN_CHECK(body != EMBED_NULL, &body, error, ENGINE_ERROR_RESOURCE);
    const unsigned int head[FLATTEN_HEAD_LIMBS] = {FLATTEN_FORMAT, MAX_TREE_FIELDS, layout->total_bits, layout->limbs,
                                                   count};
    // The bytes of the shard: the head, the layout, each sample's name and orders, the count of bodies and the
    // magnitudes
    unsigned long long bytes = KREP_HEAD_BYTES + (4ULL * FLATTEN_HEAD_LIMBS) + (8ULL * MAX_TREE_FIELDS) + 8ULL +
                               (4ULL * (unsigned long long)words);
    for (unsigned int sample = 0u; sample < count; sample += 1u)
    {
        bytes += 4ULL + (12ULL * ENGINE_AXES) +
                 EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = names[sample], .cap = PLATFORM_TEXT_TO_TERMINATOR);
    }
    KrepFileWrite write;
    VerbaLinea *const file = &write.line;
    const int begun = ok && FLATTEN_CHECK(krep_file_begun(&write, bytes) != 0, &write, error, ENGINE_ERROR_RESOURCE);
    ok = begun && FLATTEN_IO(krep_head_write(file, KREP_TYPE_SHARD) != 0, file, error) &&
         FLATTEN_IO(krep_limbs_write(file, head, FLATTEN_HEAD_LIMBS) != 0, head, error) &&
         FLATTEN_IO(krep_limbs_write(file, layout->bits, MAX_TREE_FIELDS) != 0, layout->bits, error) &&
         FLATTEN_IO(krep_limbs_write(file, layout->offset, MAX_TREE_FIELDS) != 0, layout->offset, error);
    for (unsigned int sample = 0u; ok && (sample < count); sample += 1u)
    {
        const unsigned int length = (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = names[sample],
                                                             .cap = PLATFORM_TEXT_TO_TERMINATOR);
        ok =
            FLATTEN_IO(krep_limbs_write(file, &length, 1u) != 0, &length, error) &&
            FLATTEN_IO(krep_bytes_write(file, names[sample], length) != 0, names[sample], error) &&
            FLATTEN_IO(krep_limbs_write(file, orders[sample].smooth, ENGINE_AXES) != 0, orders[sample].smooth, error) &&
            FLATTEN_IO(krep_limbs_write(file, orders[sample].background, ENGINE_AXES) != 0, orders[sample].background,
                       error) &&
            FLATTEN_IO(krep_limbs_write(file, orders[sample].comb, ENGINE_AXES) != 0, orders[sample].comb, error);
    }
    ok = ok && FLATTEN_IO(krep_words_write(file, &bodies, 1u) != 0, &bodies, error);
    for (unsigned long long at = 0ULL; ok && (at < bodies); at += 1ULL)
    {
        ok = FLATTEN_CHECK(platform_array_read(magnitudes, at, body) != 0, magnitudes, error, ENGINE_ERROR_RESOURCE) &&
             FLATTEN_IO(krep_limbs_write(file, body, layout->limbs) != 0, body, error);
    }
    ok = begun && FLATTEN_IO(krep_file_ended(&write, path, ok) != 0, path, error) && ok;

    // the shard read back as the run stores it, and compared with what the call wrote
    KrepFileRead read;
    KrepFileRead *const back = &read;
    unsigned int read_head[FLATTEN_HEAD_LIMBS] = {0u, 0u, 0u, 0u, 0u};
    unsigned int read_bits[MAX_TREE_FIELDS];
    unsigned int read_offset[MAX_TREE_FIELDS];
    const int taken = ok && FLATTEN_IO(krep_file_taken(back, path) != 0, path, error);
    ok = taken && FLATTEN_IO(krep_head_read(back, KREP_TYPE_SHARD) != 0, back, error) &&
         FLATTEN_IO(krep_limbs_read(back, read_head, FLATTEN_HEAD_LIMBS) != 0, read_head, error) &&
         FLATTEN_CHECK(
             EMBED_CALL(memor.cmp, MemoriaCfg, .src = read_head, .other = head, .bytes = EMBED_SIZEOF(head)) == 0,
             read_head, error, ENGINE_ERROR_LOGIC) &&
         FLATTEN_IO(krep_limbs_read(back, read_bits, MAX_TREE_FIELDS) != 0, read_bits, error) &&
         FLATTEN_CHECK(EMBED_CALL(memor.cmp, MemoriaCfg, .src = read_bits, .other = layout->bits,
                                  .bytes = EMBED_SIZEOF(read_bits)) == 0,
                       read_bits, error, ENGINE_ERROR_LOGIC) &&
         FLATTEN_IO(krep_limbs_read(back, read_offset, MAX_TREE_FIELDS) != 0, read_offset, error) &&
         FLATTEN_CHECK(EMBED_CALL(memor.cmp, MemoriaCfg, .src = read_offset, .other = layout->offset,
                                  .bytes = EMBED_SIZEOF(read_offset)) == 0,
                       read_offset, error, ENGINE_ERROR_LOGIC);
    for (unsigned int sample = 0u; ok && (sample < count); sample += 1u)
    {
        char name[ENGINE_PATH_CAPACITY];
        unsigned int length = 0u;
        FlattenOrders read_orders;
        ok = FLATTEN_IO(krep_limbs_read(back, &length, 1u) != 0, &length, error) &&
             FLATTEN_CHECK(length < EMBED_SIZEOF(name), &length, error, ENGINE_ERROR_LOGIC) &&
             FLATTEN_IO(krep_bytes_read(back, name, length) != 0, name, error) &&
             FLATTEN_CHECK(
                 (length ==
                  EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = names[sample], .cap = PLATFORM_TEXT_TO_TERMINATOR)) &&
                     (EMBED_CALL(memor.cmp, MemoriaCfg, .src = name, .other = names[sample], .bytes = length) == 0),
                 name, error, ENGINE_ERROR_LOGIC) &&
             FLATTEN_IO(krep_limbs_read(back, read_orders.smooth, ENGINE_AXES) != 0, read_orders.smooth, error) &&
             FLATTEN_IO(krep_limbs_read(back, read_orders.background, ENGINE_AXES) != 0, read_orders.background,
                        error) &&
             FLATTEN_IO(krep_limbs_read(back, read_orders.comb, ENGINE_AXES) != 0, read_orders.comb, error) &&
             FLATTEN_CHECK(EMBED_CALL(memor.cmp, MemoriaCfg, .src = &read_orders, .other = &orders[sample],
                                      .bytes = EMBED_SIZEOF(read_orders)) == 0,
                           &read_orders, error, ENGINE_ERROR_LOGIC);
    }
    unsigned long long read_bodies = 0ULL;
    ok = ok && FLATTEN_IO(krep_words_read(back, &read_bodies, 1u) != 0, &read_bodies, error) &&
         FLATTEN_CHECK(read_bodies == bodies, &read_bodies, error, ENGINE_ERROR_LOGIC);
    for (unsigned long long at = 0ULL; ok && (at < bodies); at += 1ULL)
    {
        ok = FLATTEN_IO(krep_limbs_read(back, again, layout->limbs) != 0, again, error) &&
             FLATTEN_CHECK(platform_array_read(magnitudes, at, body) != 0, magnitudes, error, ENGINE_ERROR_RESOURCE) &&
             FLATTEN_CHECK(EMBED_CALL(memor.cmp, MemoriaCfg, .src = again, .other = body,
                                      .bytes = (embed_word)layout->limbs * EMBED_SIZEOF(unsigned int)) == 0,
                           again, error, ENGINE_ERROR_LOGIC);
    }
    ok = ok && FLATTEN_CHECK(back->at == back->size, back, error, ENGINE_ERROR_LOGIC);
    if (taken)
    {
        krep_file_given(back);
    }
    platform_cell_released(body, platform_place_g_program_owner);
    return ok;
}

int flatten_read(const char *set, FlattenResident *resident, EngineError *error)
{
    if (error == EMBED_NULL)
    {
        return 0;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = resident, .bytes = EMBED_SIZEOF(*resident), .val = 0);
    char path[ENGINE_PATH_CAPACITY];
    VerbaLinea formed_line_1 = mmgr_line_over(path, EMBED_SIZEOF(path));
    mmgr_line_put(&formed_line_1, set);
    mmgr_line_put(&formed_line_1, "/flattened.iapx");
    (void)mmgr_line_finish(&formed_line_1);
    const int written = (int)formed_line_1.at;
    const int named = (written > 0) && ((embed_word)written < EMBED_SIZEOF(path));
    KrepFileRead read;
    KrepFileRead *const file = &read;
    read.bytes = EMBED_NULL;
    read.mapped = 0;
    // the give-back below runs even where no take did, and it reads this cell
    read.cell = EMBED_NULL;
    unsigned int head[FLATTEN_HEAD_LIMBS] = {0u, 0u, 0u, 0u, 0u};
    int ok =
        FLATTEN_CHECK(named, set, error, ENGINE_ERROR_REQUEST) &&
        FLATTEN_IO(krep_file_taken(file, path) != 0, path, error) &&
        FLATTEN_IO(krep_head_read(file, KREP_TYPE_SHARD) != 0, file, error) &&
        FLATTEN_IO(krep_limbs_read(file, head, FLATTEN_HEAD_LIMBS) != 0, head, error) &&
        FLATTEN_CHECK(head[0] == FLATTEN_FORMAT, &head[0], error, ENGINE_ERROR_REQUEST) &&
        FLATTEN_CHECK(head[1] == MAX_TREE_FIELDS, &head[1], error, ENGINE_ERROR_LOGIC) &&
        FLATTEN_IO(krep_limbs_read(file, resident->layout.bits, MAX_TREE_FIELDS) != 0, resident->layout.bits, error) &&
        FLATTEN_IO(krep_limbs_read(file, resident->layout.offset, MAX_TREE_FIELDS) != 0, resident->layout.offset,
                   error);
    resident->layout.total_bits = head[2];
    resident->layout.limbs = head[3];
    resident->samples = head[4];
    // The resident's names, orders, offsets and magnitudes last past this call until its release. No call below the
    // caller holds that life: the persistent tier
    resident->names = ok ? (char **)platform_cell_cleared((embed_word)resident->samples + 1u, EMBED_SIZEOF(char *),
                                                          platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT)
                         : EMBED_NULL;
    resident->orders =
        ok ? (FlattenOrders *)platform_cell_cleared((embed_word)resident->samples + 1u, EMBED_SIZEOF(FlattenOrders),
                                                    platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT)
           : EMBED_NULL;
    resident->offset_halves =
        ok ? (int *)platform_cell_cleared(((embed_word)resident->samples + 1u) * ENGINE_AXES, EMBED_SIZEOF(int),
                                          platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT)
           : EMBED_NULL;
    ok = ok && FLATTEN_CHECK((resident->names != EMBED_NULL) && (resident->orders != EMBED_NULL) &&
                                 (resident->offset_halves != EMBED_NULL),
                             &resident->names, error, ENGINE_ERROR_RESOURCE);
    for (unsigned int sample = 0u; ok && (sample < resident->samples); sample += 1u)
    {
        unsigned int length = 0u;
        ok = FLATTEN_IO(krep_limbs_read(file, &length, 1u) != 0, &length, error) &&
             FLATTEN_CHECK(length < 1024u, &length, error, ENGINE_ERROR_LOGIC);
        resident->names[sample] =
            ok ? (char *)platform_cell_cleared((embed_word)length + 1u, 1u, platform_place_g_program_owner,
                                               PLATFORM_TIER_PERSISTENT)
               : EMBED_NULL;
        FlattenOrders *const orders = &resident->orders[sample];
        ok = ok &&
             FLATTEN_CHECK(resident->names[sample] != EMBED_NULL, &resident->names[sample], error,
                           ENGINE_ERROR_RESOURCE) &&
             FLATTEN_IO(krep_bytes_read(file, resident->names[sample], length) != 0, resident->names[sample], error) &&
             FLATTEN_IO(krep_limbs_read(file, orders->smooth, ENGINE_AXES) != 0, orders->smooth, error) &&
             FLATTEN_IO(krep_limbs_read(file, orders->background, ENGINE_AXES) != 0, orders->background, error) &&
             FLATTEN_IO(krep_limbs_read(file, orders->comb, ENGINE_AXES) != 0, orders->comb, error);
        for (unsigned int axis = 0u; ok && (axis < ENGINE_AXES); axis += 1u)
        {
            ok = FLATTEN_CHECK((orders->background[axis] & 1u) == 0u, &orders->background[axis], error,
                               ENGINE_ERROR_LOGIC);
            const unsigned int comb_moves = (orders->comb[axis] >= 2u) ? (orders->comb[axis] - 1u) : 0u;
            // a parity is 0 or 1, which re-signs to int exactly
            resident->offset_halves[((embed_word)sample * ENGINE_AXES) + axis] =
                -(int)((orders->smooth[axis] + comb_moves) & 1u);
        }
    }
    ok =
        ok && FLATTEN_IO(krep_words_read(file, &resident->bodies, 1u) != 0, &resident->bodies, error) &&
        FLATTEN_CHECK((resident->layout.limbs != 0u) && (resident->layout.total_bits <= (32u * resident->layout.limbs)),
                      &resident->layout, error, ENGINE_ERROR_LOGIC);
    const embed_word words = ok ? (embed_word)resident->bodies * resident->layout.limbs : 0u;
    // the resident keeps the magnitudes until its caller gives it back: the persistent tier
    resident->magnitudes =
        ok ? (unsigned int *)platform_cell_taken((words + 1u) * EMBED_SIZEOF(unsigned int),
                                                 platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT)
           : EMBED_NULL;
    ok = ok && FLATTEN_CHECK(resident->magnitudes != EMBED_NULL, &resident->magnitudes, error, ENGINE_ERROR_RESOURCE) &&
         FLATTEN_IO(krep_limbs_read(file, resident->magnitudes, words) != 0, resident->magnitudes, error) &&
         FLATTEN_CHECK(file->at == file->size, file, error, ENGINE_ERROR_LOGIC);
    krep_file_given(file);
    if (ok == 0)
    {
        flatten_release(resident);
    }
    return ok;
}

void flatten_release(FlattenResident *resident)
{
    for (unsigned int sample = 0u; (resident->names != EMBED_NULL) && (sample < resident->samples); sample += 1u)
    {
        platform_cell_released(resident->names[sample], platform_place_g_program_owner);
    }
    platform_cell_released(resident->names, platform_place_g_program_owner);
    platform_cell_released(resident->orders, platform_place_g_program_owner);
    platform_cell_released(resident->offset_halves, platform_place_g_program_owner);
    platform_cell_released(resident->magnitudes, platform_place_g_program_owner);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = resident, .bytes = EMBED_SIZEOF(*resident), .val = 0);
}

static int flatten_header(const char *set, const char *name, unsigned int header[4], EngineError *error)
{
    unsigned long long extent[4] = {0ULL, 0ULL, 0ULL, 0ULL};
    const int ok = FLATTEN_CHECK(engine_iapx_head(set, name, extent, error) == 0L, name, error, ENGINE_ERROR_REQUEST) &&
                   FLATTEN_CHECK((extent[0] <= 0xFFFFFFFFULL) && (extent[1] <= 0xFFFFFFFFULL) &&
                                     (extent[2] <= 0xFFFFFFFFULL) && (extent[3] <= 0xFFFFFFFFULL),
                                 extent, error, ENGINE_ERROR_REQUEST);
    for (unsigned int axis = 0u; axis < 4u; axis += 1u)
    {
        header[axis] = ok ? (unsigned int)extent[axis] : 0u;
    }
    return ok;
}

// each sample's orders, its own where the request gives them and the shared ones where it does not. An odd background
// order errors here, before the code reads any sample
static int flatten_orders(const FlattenSetRequest *request, FlattenOrders *orders, EngineError *error)
{
    int ok = 1;
    for (unsigned int sample = 0u; ok && (sample < request->count); sample += 1u)
    {
        if (request->orders != EMBED_NULL)
        {
            orders[sample] = request->orders[sample];
        }
        else
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = orders[sample].smooth, .src = request->smooth_orders,
                       .bytes = EMBED_SIZEOF(orders[sample].smooth));
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = orders[sample].background, .src = request->background_orders,
                       .bytes = EMBED_SIZEOF(orders[sample].background));
            EMBED_CALL(memor.set, MemoriaCfg, .dst = orders[sample].comb, .bytes = EMBED_SIZEOF(orders[sample].comb),
                       .val = 0);
        }
        for (unsigned int axis = 0u; ok && (axis < ENGINE_AXES); axis += 1u)
        {
            ok = FLATTEN_CHECK((orders[sample].background[axis] & 1u) == 0u, &orders[sample].background[axis], error,
                               ENGINE_ERROR_REQUEST);
        }
    }
    return ok;
}

unsigned long long flatten_set_bytes(const FlattenSetRequest *request)
{
    if ((request == EMBED_NULL) || (request->error == EMBED_NULL) || (request->count == 0u))
    {
        return 0ULL;
    }
    EngineError *const error = request->error;
    FlattenOrders *const orders =
        (FlattenOrders *)platform_cell_taken(((embed_word)request->count + 1u) * EMBED_SIZEOF(FlattenOrders),
                                             platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    int ok = FLATTEN_CHECK(orders != EMBED_NULL, &orders, error, ENGINE_ERROR_RESOURCE) &&
             flatten_orders(request, orders, error);
    unsigned int largest[3] = {0u, 0u, 0u};
    unsigned int max_frames = 0u;
    unsigned long long lanes = 0ULL;
    // the planes of the unit sweep grow with the orders. The widest sample gives them, at the largest view
    for (unsigned int sample = 0u; ok && (sample < request->count); sample += 1u)
    {
        unsigned int header[4] = {0u, 0u, 0u, 0u};
        ok = flatten_header(request->set, request->names[sample], header, error);
        for (unsigned int axis = 0u; ok && (axis < 3u); axis += 1u)
        {
            largest[axis] = (header[axis + 1u] > largest[axis]) ? header[axis + 1u] : largest[axis];
        }
        max_frames = (header[0] > max_frames) ? header[0] : max_frames;
        const unsigned long long held = (unsigned long long)header[0] * header[1] * header[2] * header[3];
        lanes = (held > lanes) ? held : lanes;
    }
    unsigned long long residual = 0ULL;
    for (unsigned int sample = 0u; ok && (sample < request->count); sample += 1u)
    {
        EngineResidualRequest widest;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &widest, .bytes = EMBED_SIZEOF(widest), .val = 0);
        widest.depth = largest[0];
        widest.height = largest[1];
        widest.width = largest[2];
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = widest.smooth_orders, .src = orders[sample].smooth,
                   .bytes = EMBED_SIZEOF(widest.smooth_orders));
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = widest.background_orders, .src = orders[sample].background,
                   .bytes = EMBED_SIZEOF(widest.background_orders));
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = widest.comb, .src = orders[sample].comb,
                   .bytes = EMBED_SIZEOF(widest.comb));
        widest.unit_sweep = ENGINE_RESIDUAL_BY_UNIT_SWEEP;
        // the engine refuses orders past its limbs before it takes a cell for them
        const unsigned long long bytes =
            (engine_residual_limbs(&widest) <= ENGINE_RESIDUAL_LIMBS) ? engine_residual_bytes(&widest) : 0ULL;
        residual = (bytes > residual) ? bytes : residual;
    }
    platform_cell_released(orders, platform_place_g_program_owner);
    const embed_word max_voxels = (embed_word)largest[0] * largest[1] * largest[2];
    if ((ok == 0) || (max_voxels == 0u))
    {
        return 0ULL;
    }
    MaxTreeLayout layout;
    max_tree_layout(largest[0], largest[1], largest[2], max_frames, request->count, &layout);
    const unsigned long long body_room = (request->body_room != 0ULL) ? request->body_room : max_voxels;
    return tower_job_bytes(lanes, 0) + residual + max_tree_objects_bytes(max_voxels, (embed_word)body_room) +
           platform_cell_bytes((body_room + 1ULL) * layout.limbs * EMBED_SIZEOF(unsigned int));
}

int flatten_set(const FlattenSetRequest *request)
{
    if ((request == EMBED_NULL) || (request->error == EMBED_NULL))
    {
        return 0;
    }
    EngineError *const error = request->error;
    const char *const set = request->set;
    char *const *const names = request->names;
    const unsigned int count = request->count;
    FlattenOrders *const orders =
        (FlattenOrders *)platform_cell_taken(((embed_word)count + 1u) * EMBED_SIZEOF(FlattenOrders),
                                             platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    int ok = FLATTEN_CHECK(orders != EMBED_NULL, &orders, error, ENGINE_ERROR_RESOURCE) &&
             flatten_orders(request, orders, error);
    unsigned int largest[3] = {0u, 0u, 0u};
    unsigned int max_frames = 0u;
    unsigned long long all_frames = 0ULL;
    for (unsigned int sample = 0u; ok && (sample < count); sample += 1u)
    {
        unsigned int header[4] = {0u, 0u, 0u, 0u};
        ok = flatten_header(set, names[sample], header, error);
        for (unsigned int axis = 0u; ok && (axis < 3u); axis += 1u)
        {
            largest[axis] = (header[axis + 1u] > largest[axis]) ? header[axis + 1u] : largest[axis];
        }
        max_frames = (ok && (header[0] > max_frames)) ? header[0] : max_frames;
        all_frames += ok ? (unsigned long long)header[0] : 0ULL;
    }
    if (ok == 0)
    {
        platform_cell_released(orders, platform_place_g_program_owner);
        return 0;
    }
    MaxTreeLayout layout;
    max_tree_layout(largest[0], largest[1], largest[2], max_frames, count, &layout);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  flatten: ");
        mmgr_line_decimal(output_line, count, 1u);
        mmgr_line_put(output_line, " samples, ");
        mmgr_line_decimal(output_line, all_frames, 1u);
        mmgr_line_put(output_line, " frames, largest view ");
        mmgr_line_decimal(output_line, largest[0], 1u);
        mmgr_line_put(output_line, "x");
        mmgr_line_decimal(output_line, largest[1], 1u);
        mmgr_line_put(output_line, "x");
        mmgr_line_decimal(output_line, largest[2], 1u);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  one vector magnitude per body: ");
        mmgr_line_decimal(output_line, layout.total_bits, 1u);
        mmgr_line_put(output_line, " bits, ");
        mmgr_line_decimal(output_line, layout.limbs, 1u);
        mmgr_line_put(output_line, " limbs");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    const embed_word max_voxels = (embed_word)largest[0] * largest[1] * largest[2];
    // One frame's packed bodies on the device, its capacity grown to the max that any frame finds. The host gathers
    // the set's as the code packs each frame
    unsigned int *magnitudes = EMBED_NULL;
    embed_word device_capacity = 0u;
    // One frame's packed bodies on the host, and the bodies of every frame. Those grow across every sample. They thus
    // go on the movable tier, a body of the layout's limbs each
    unsigned int *frame_bodies = EMBED_NULL;
    PlatformArray gathered;
    platform_array_begun(&gathered, (unsigned long long)layout.limbs * EMBED_SIZEOF(unsigned int),
                         platform_place_g_program_owner, PLATFORM_TIER_MOVABLE);
    // the engine's lanes and residual, and the max tree's cells with the room of the request's bodies. The call takes
    // each once, for the largest view, before the frames run
    EngineResidualRequest widest;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &widest, .bytes = EMBED_SIZEOF(widest), .val = 0);
    widest.depth = largest[0];
    widest.height = largest[1];
    widest.width = largest[2];
    widest.unit_sweep = ENGINE_RESIDUAL_BY_UNIT_SWEEP;
    widest.error = error;
    ok = ok && (engine_residual_reserve(&widest) == 0L);
    const unsigned long long body_room = (request->body_room != 0ULL) ? request->body_room : max_voxels;
    ok = ok && max_tree_objects_reserve(max_voxels, (embed_word)body_room, error);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  one frame at a time: the residual by the unit sweeps, stored in ");
        mmgr_line_decimal(output_line, ENGINE_RESIDUAL_LIMBS, 1u);
        mmgr_line_put(output_line, " limbs a lane");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    unsigned long long bodies = 0ULL;
    unsigned long long lost_bits = 0ULL;
    unsigned long long frames_done = 0ULL;
    unsigned long long proofs = 0ULL;
    unsigned long long read_us = 0ULL;
    unsigned long long device_us = 0ULL;
    unsigned long long residual_us = 0ULL;
    unsigned long long graded = 0ULL;
    unsigned long long graded_differ = 0ULL;
    const unsigned long long began = engine_clock_microseconds();
    for (unsigned int sample = 0u; ok && (sample < count); sample += 1u)
    {
        unsigned long long mark = engine_clock_microseconds();
        unsigned long long extent[4] = {0ULL, 0ULL, 0ULL, 0ULL};
        unsigned short *volume = EMBED_NULL;
        EngineSignum volume_root;
        ok = FLATTEN_CHECK(engine_iapx_load(set, names[sample], extent, &volume, &volume_root, EMBED_NULL, error) == 0L,
                           names[sample], error, ENGINE_ERROR_REQUEST) &&
             FLATTEN_CHECK((extent[0] <= max_frames) && ((extent[1] * extent[2] * extent[3]) <= max_voxels), extent,
                           error, ENGINE_ERROR_LOGIC);
        const unsigned int header[4] = {ok ? (unsigned int)extent[0] : 0u, ok ? (unsigned int)extent[1] : 0u,
                                        ok ? (unsigned int)extent[2] : 0u, ok ? (unsigned int)extent[3] : 0u};
        const embed_word voxels = (embed_word)header[1] * header[2] * header[3];
        read_us += engine_clock_microseconds() - mark;
        for (unsigned int frame = 0u; ok && (frame < header[0]); frame += 1u)
        {
            mark = engine_clock_microseconds();
            int offset_halves[ENGINE_AXES] = {0, 0, 0};
            EngineResidualRequest residual_request;
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &residual_request, .bytes = EMBED_SIZEOF(residual_request),
                       .val = 0);
            residual_request.volume = &volume[frame * voxels];
            residual_request.depth = header[1];
            residual_request.height = header[2];
            residual_request.width = header[3];
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = residual_request.smooth_orders, .src = orders[sample].smooth,
                       .bytes = EMBED_SIZEOF(residual_request.smooth_orders));
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = residual_request.background_orders,
                       .src = orders[sample].background, .bytes = EMBED_SIZEOF(residual_request.background_orders));
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = residual_request.comb, .src = orders[sample].comb,
                       .bytes = EMBED_SIZEOF(residual_request.comb));
            residual_request.unit_sweep = ENGINE_RESIDUAL_BY_UNIT_SWEEP;
            residual_request.offset_halves = offset_halves;
            residual_request.error = error;
            const unsigned int *device_residual = EMBED_NULL;
            ok = FLATTEN_CHECK(engine_residual(&residual_request, &device_residual) == 0L, &residual_request, error,
                               ENGINE_ERROR_REQUEST);
            const unsigned long long swept = engine_clock_microseconds() - mark;
            residual_us += swept;
            device_us += swept;
            mark = engine_clock_microseconds();
            unsigned int proof_count = 0u;
            unsigned int differ = 0u;
            MaxTreeObjectsRequest objects;
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &objects, .bytes = EMBED_SIZEOF(objects), .val = 0);
            objects.error = error;
            objects.device_residual = device_residual;
            objects.depth = header[1];
            objects.height = header[2];
            objects.width = header[3];
            objects.proof_count = &proof_count;
            objects.grade = (unsigned int)(frame == 0u);
            objects.faces_differ = &differ;
            const long found = ok ? max_tree_objects(&objects) : -1L;
            ok = (found >= 0L);
            // a frame's capacity has room for one body more than it found, and a frame of none still has a place to
            // pack into
            const embed_word frame_capacity = ok ? ((embed_word)found + 1u) : 0u;
            // The magnitudes are a temporary cell of the pool of the device. The calls of each frame give their own
            // cells back before they return. The magnitudes are thus the newest cell at each regrow, and the take of
            // the larger cell leaves no hole
            if (ok && (frame_capacity > device_capacity))
            {
                tessera_job_given(magnitudes, (unsigned int)platform_place_g_engine_owner);
                void *cell = EMBED_NULL;
                ok = FLATTEN_CHECK(tessera_job_cell_taken((unsigned long long)frame_capacity * layout.limbs *
                                                              EMBED_SIZEOF(unsigned int),
                                                          (unsigned int)platform_place_g_engine_owner, &cell),
                                   &magnitudes, error, ENGINE_ERROR_RESOURCE);
                // Explicit cast reads the cell as the limbs that it holds
                magnitudes = (unsigned int *)cell;
                // the host's copy of a frame is a temporary cell of the same room, taken again with the magnitudes
                platform_cell_released(frame_bodies, platform_place_g_program_owner);
                frame_bodies =
                    ok ? (unsigned int *)platform_cell_taken(frame_capacity * layout.limbs * EMBED_SIZEOF(unsigned int),
                                                             platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
                       : EMBED_NULL;
                ok = ok && FLATTEN_CHECK(frame_bodies != EMBED_NULL, &frame_bodies, error, ENGINE_ERROR_RESOURCE);
                device_capacity = ok ? frame_capacity : 0u;
            }
            ok = ok &&
                 FLATTEN_CHECK((found == 0L) || platform_array_counted(&gathered, bodies + (unsigned long long)found),
                               &gathered, error, ENGINE_ERROR_RESOURCE);
            unsigned long long lost = 0ULL;
            MaxTreePackRequest pack;
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &pack, .bytes = EMBED_SIZEOF(pack), .val = 0);
            pack.error = error;
            pack.layout = &layout;
            pack.sample = sample;
            pack.frame = frame;
            pack.device_magnitudes = ok ? magnitudes : EMBED_NULL;
            pack.mismatches = &lost;
            ok = ok &&
                 FLATTEN_CHECK(max_tree_pack(&pack) == found, pack.device_magnitudes, error, ENGINE_ERROR_LOGIC) &&
                 FLATTEN_CHECK(
                     tessera_job_crossed_out(frame_bodies, magnitudes,
                                             (unsigned long long)found * layout.limbs * EMBED_SIZEOF(unsigned int)),
                     frame_bodies, error, ENGINE_ERROR_RESOURCE);
            for (long body = 0L; ok && (body < found); body += 1L)
            {
                // body is at least 0 and below found. It thus widens from long to the counts exactly
                ok = FLATTEN_CHECK(platform_array_written(&gathered, bodies + (unsigned long long)body,
                                                          &frame_bodies[(embed_word)body * layout.limbs]) != 0,
                                   &gathered, error, ENGINE_ERROR_RESOURCE);
            }
            device_us += engine_clock_microseconds() - mark;
            bodies += ok ? (unsigned long long)found : 0ULL;
            lost_bits += lost;
            graded += (unsigned long long)(frame == 0u);
            graded_differ += (unsigned long long)differ;
            proofs += (unsigned long long)proof_count;
            frames_done += ok ? 1ULL : 0ULL;
        }
        platform_cell_released(volume, platform_place_g_program_owner);
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            mmgr_line_put_columns(output_line, names[sample], 24u);
            mmgr_line_put(output_line, " ");
            mmgr_line_decimal_columns(output_line, ok ? header[0] : 0u, 4u);
            mmgr_line_put(output_line, " frames, ");
            mmgr_line_decimal_columns(output_line, bodies, 8u);
            mmgr_line_put(output_line, " bodies so far");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        platform_line_flushed();
    }
    const unsigned long long wall = engine_clock_microseconds() - began;
    const unsigned long long bytes = bodies * (unsigned long long)layout.limbs * 4ULL;
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "\n  flattened ");
        mmgr_line_decimal(output_line, frames_done, 1u);
        mmgr_line_put(output_line, " frames into ");
        mmgr_line_decimal(output_line, bodies, 1u);
        mmgr_line_put(output_line, " bodies, ");
        mmgr_line_decimal(output_line, (frames_done != 0ULL) ? (bodies / frames_done) : 0ULL, 1u);
        mmgr_line_put(output_line, " per frame");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  gathered on the host: ");
        mmgr_line_decimal(output_line, bytes, 1u);
        mmgr_line_put(output_line, " bytes, ");
        mmgr_line_decimal(output_line, bytes >> 20u, 1u);
        mmgr_line_put(output_line, " MiB, for the whole set; the device stored one frame's bodies, ");
        mmgr_line_decimal(output_line, (device_capacity != 0u) ? (unsigned long long)(device_capacity - 1u) : 0ULL, 1u);
        mmgr_line_put(output_line, " at max");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  component counts proved on ");
        mmgr_line_decimal(output_line, proofs, 1u);
        mmgr_line_put(output_line, " of ");
        mmgr_line_decimal(output_line, frames_done, 1u);
        mmgr_line_put(output_line, " frames; round trip lost ");
        mmgr_line_decimal(output_line, lost_bits, 1u);
        mmgr_line_put(output_line, " bits");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  codebook graded on ");
        mmgr_line_decimal(output_line, graded, 1u);
        mmgr_line_put(output_line, " frames against the full exact key: ");
        mmgr_line_decimal(output_line, graded_differ, 1u);
        mmgr_line_put(output_line, " faces chosen differently");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_decimal(output_line, wall / 1000ULL, 1u);
        mmgr_line_put(output_line, " ms: loading and proving the .iapx ");
        mmgr_line_decimal(output_line, read_us / 1000ULL, 1u);
        mmgr_line_put(output_line, " ms, the device ");
        mmgr_line_decimal(output_line, device_us / 1000ULL, 1u);
        mmgr_line_put(output_line, " ms, of which the residual ");
        mmgr_line_decimal(output_line, residual_us / 1000ULL, 1u);
        mmgr_line_put(output_line, " ms");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    max_tree_profile_report();
    char iapx_path[ENGINE_PATH_CAPACITY];
    VerbaLinea formed_line_2 = mmgr_line_over(iapx_path, EMBED_SIZEOF(iapx_path));
    mmgr_line_put(&formed_line_2, set);
    mmgr_line_put(&formed_line_2, "/flattened.iapx");
    (void)mmgr_line_finish(&formed_line_2);
    const int named = (int)formed_line_2.at;
    const int proved =
        ok &&
        FLATTEN_CHECK((named > 0) && ((embed_word)named < EMBED_SIZEOF(iapx_path)), set, error, ENGINE_ERROR_REQUEST) &&
        FLATTEN_CHECK((lost_bits == 0ULL) && (proofs == frames_done), &proofs, error, ENGINE_ERROR_LOGIC);
    const int written =
        proved && flatten_write_iapx(iapx_path, &layout, names, orders, count, &gathered, bodies, error);
    if (written)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  the vector magnitudes are on disk: ");
        mmgr_line_put(output_line, iapx_path);
        mmgr_line_put(output_line, ", ");
        mmgr_line_decimal(output_line, bodies, 1u);
        mmgr_line_put(output_line, " bodies, read back equal limb for limb");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    tessera_job_given(magnitudes, (unsigned int)platform_place_g_engine_owner);
    platform_cell_released(frame_bodies, platform_place_g_program_owner);
    platform_array_ended(&gathered);
    platform_cell_released(orders, platform_place_g_program_owner);
    return written;
}
