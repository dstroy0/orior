// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// engine_residual.cu: the residual: keys, planes and their growth
#include "../../../includes/compute/tessera/tessera_job.h"
#include "../../../includes/platform/platform.h"
#include "../../../includes/platform/platform_device.h"
#include "engine_internal.h"
#include "memoria_operor/memoria_operor.h"

static EngineResidualResident s_residual_resident;

static EngineResidualPlanesResident s_residual_planes_resident;

static EngineResidualResults s_residual_results;

static int engine_residual_key(const EngineResidualRequest *request, unsigned int limbs)
{
    EngineResidualResident *const resident = &s_residual_resident;
    EngineError *const error = request->error;
    if ((resident->key != EMBED_NULL) &&
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = resident->smooth_orders, .other = request->smooth_orders,
                    .bytes = EMBED_SIZEOF(resident->smooth_orders)) == 0) &&
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = resident->background_orders, .other = request->background_orders,
                    .bytes = EMBED_SIZEOF(resident->background_orders)) == 0) &&
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = resident->comb, .other = request->comb,
                    .bytes = EMBED_SIZEOF(resident->comb)) == 0) &&
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = resident->smooth_spaced, .other = request->smooth_spaced,
                    .bytes = EMBED_SIZEOF(resident->smooth_spaced)) == 0) &&
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = resident->background_spaced, .other = request->background_spaced,
                    .bytes = EMBED_SIZEOF(resident->background_spaced)) == 0))
    {
        return 1;
    }
    cycle_key_release(resident->key);
    resident->key = EMBED_NULL;
    EngineStep program[RESIDUAL_STEPS];
    if (!ENGINE_CHECK(residual_program(request, program) != RESIDUAL_ERROR, request->smooth_orders, error,
                      ENGINE_ERROR_REQUEST))
    {
        return 0;
    }
    CycleKey *key = EMBED_NULL;
    const long bits = engine_key_encode(program, RESIDUAL_STEPS, &key, error);
    // The call checks that bits is not negative before it re-signs to unsigned long
    const int imprinted =
        ENGINE_CHECK(bits >= 0L, program, error, ENGINE_ERROR_REQUEST) &&
        ENGINE_CHECK((unsigned long)bits <= (32UL * limbs), request->background_orders, error, ENGINE_ERROR_REQUEST);
    if (imprinted == 0)
    {
        cycle_key_release(key);
        return 0;
    }
    resident->key = key;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = resident->smooth_orders, .src = request->smooth_orders,
               .bytes = EMBED_SIZEOF(resident->smooth_orders));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = resident->background_orders, .src = request->background_orders,
               .bytes = EMBED_SIZEOF(resident->background_orders));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = resident->comb, .src = request->comb,
               .bytes = EMBED_SIZEOF(resident->comb));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = resident->smooth_spaced, .src = request->smooth_spaced,
               .bytes = EMBED_SIZEOF(resident->smooth_spaced));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = resident->background_spaced, .src = request->background_spaced,
               .bytes = EMBED_SIZEOF(resident->background_spaced));
    return 1;
}

static void engine_residual_free(void)
{
    EngineResidualResident *const resident = &s_residual_resident;
    // the cells go back newest first, and tessera_job_given passes over an EMBED_NULL cell
    tessera_job_given(resident->check, platform_place_g_engine_owner);
    tessera_job_given(resident->residual, platform_place_g_engine_owner);
    tessera_job_given(resident->volume, platform_place_g_engine_owner);
    resident->volume = EMBED_NULL;
    resident->residual = EMBED_NULL;
    resident->check = EMBED_NULL;
    resident->volume_voxels = 0u;
    resident->residual_words = 0u;
    resident->check_words = 0u;
}

// A buffer of `wanted` units on the device, a persistent cell of the pool of the device taken once. The cell is
// persistent because the caller reads the residual after the call returns, until the next call or the release. A
// buffer that contains `wanted` stays as it is. A buffer that contains less refuses the call, and the call takes
// nothing again
static int engine_residual_cell_reserve(void **buffer, embed_word *buffer_size, embed_word wanted, embed_word unit,
                                        EngineError *error)
{
    if (wanted <= *buffer_size)
    {
        return 1;
    }
    if (!ENGINE_CHECK(*buffer_size == 0u, buffer, error, ENGINE_ERROR_RESOURCE))
    {
        return 0;
    }
    const int ok = ENGINE_CHECK(
        tessera_job_persistent_taken((unsigned long long)wanted * unit, platform_place_g_engine_owner, buffer), buffer,
        error, ENGINE_ERROR_RESOURCE);
    *buffer_size = (ok != 0) ? wanted : 0u;
    return ok;
}

// the lanes, the residual in `limbs` limbs a lane, and the check where the call proves the residual
static int engine_residual_cells_reserve(embed_word voxels, unsigned int limbs, int proving, EngineError *error)
{
    EngineResidualResident *const resident = &s_residual_resident;
    const embed_word words = voxels * limbs;
    return engine_residual_cell_reserve((void **)&resident->volume, &resident->volume_voxels, voxels,
                                        EMBED_SIZEOF(unsigned short), error) &&
           engine_residual_cell_reserve((void **)&resident->residual, &resident->residual_words, words,
                                        EMBED_SIZEOF(unsigned int), error) &&
           ((proving == 0) || engine_residual_cell_reserve((void **)&resident->check, &resident->check_words, words,
                                                           EMBED_SIZEOF(unsigned int), error));
}

// the unit sweep's request for a residual request, its lanes not yet on the device
static void engine_residual_sweep_of(const EngineResidualRequest *request, UnitSweepRequest *sweep)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = sweep, .bytes = EMBED_SIZEOF(*sweep), .val = 0);
    sweep->depth = request->depth;
    sweep->height = request->height;
    sweep->width = request->width;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = sweep->smooth_orders, .src = request->smooth_orders,
               .bytes = EMBED_SIZEOF(sweep->smooth_orders));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = sweep->background_orders, .src = request->background_orders,
               .bytes = EMBED_SIZEOF(sweep->background_orders));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = sweep->comb, .src = request->comb, .bytes = EMBED_SIZEOF(sweep->comb));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = sweep->smooth_spaced, .src = request->smooth_spaced,
               .bytes = EMBED_SIZEOF(sweep->smooth_spaced));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = sweep->background_spaced, .src = request->background_spaced,
               .bytes = EMBED_SIZEOF(sweep->background_spaced));
}

extern "C" unsigned long long engine_residual_limbs(const EngineResidualRequest *request)
{
    UnitSweepRequest sweep;
    engine_residual_sweep_of(request, &sweep);
    return (unit_sweep_bits(&sweep) + 31ULL) / 32ULL;
}

extern "C" unsigned long long engine_residual_bytes(const EngineResidualRequest *request)
{
    const unsigned long long voxels = (unsigned long long)request->depth * request->height * request->width;
    const unsigned long long limbs = (request->limbs != 0u) ? request->limbs : ENGINE_RESIDUAL_LIMBS;
    // each a cell of the device pool
    const unsigned long long lanes = platform_cell_bytes(voxels * EMBED_SIZEOF(unsigned short));
    const unsigned long long residual = platform_cell_bytes(voxels * limbs * EMBED_SIZEOF(unsigned int));
    UnitSweepRequest sweep;
    engine_residual_sweep_of(request, &sweep);
    const int proving = (request->unit_sweep == ENGINE_RESIDUAL_BOTH_PROVED) ? 1 : 0;
    const int sweep_runs = (request->unit_sweep != ENGINE_RESIDUAL_BY_KEY) ? 1 : 0;
    return lanes + residual + ((proving != 0) ? residual : 0ULL) +
           ((sweep_runs != 0) ? unit_sweep_bytes(&sweep) : 0ULL);
}

extern "C" long engine_residual_reserve(const EngineResidualRequest *request)
{
    if ((request == EMBED_NULL) || (request->error == EMBED_NULL))
    {
        return ENGINE_ERROR;
    }
    EngineError *const error = request->error;
    const unsigned long long plane_voxels = (unsigned long long)request->height * request->width;
    const unsigned long long voxels = (plane_voxels <= 0xFFFFFFFFULL) ? (plane_voxels * request->depth) : 0ULL;
    const unsigned int limbs = (request->limbs != 0u) ? request->limbs : ENGINE_RESIDUAL_LIMBS;
    const int proving = (request->unit_sweep == ENGINE_RESIDUAL_BOTH_PROVED) ? 1 : 0;
    const int reserved = ENGINE_CHECK((voxels != 0ULL) && (voxels <= (0xFFFFFFFFULL / ENGINE_RESIDUAL_LIMBS)),
                                      &request->depth, error, ENGINE_ERROR_REQUEST) &&
                         ENGINE_CHECK(limbs <= ENGINE_RESIDUAL_LIMBS, &request->limbs, error, ENGINE_ERROR_REQUEST) &&
                         engine_residual_cells_reserve((embed_word)voxels, limbs, proving, error);
    return (reserved != 0) ? 0L : ENGINE_ERROR;
}

extern "C" void engine_resident_release(void)
{
    EngineResidualResident *const resident = &s_residual_resident;
    engine_residual_free();
    cycle_key_release(resident->key);
    resident->key = EMBED_NULL;
    EngineResidualPlanesResident *const planes = &s_residual_planes_resident;
    tessera_job_given(planes->residual, platform_place_g_engine_owner);
    tessera_job_given(planes->planes, platform_place_g_engine_owner);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = planes, .bytes = EMBED_SIZEOF(*planes), .val = 0);
    unit_sweep_release();
    max_tree_resident_release();
    tower_resident_release();
    entry_spans_released();
}

// the parity of the half voxels both terms move along an axis: the smooth order's, and a comb of n's n - 1
static unsigned int engine_residual_half(const unsigned int smooth_orders[ENGINE_AXES],
                                         const unsigned int comb[ENGINE_AXES], unsigned int axis)
{
    const unsigned int comb_moves = (comb[axis] >= 2u) ? (comb[axis] - 1u) : 0u;
    return (smooth_orders[axis] + comb_moves) & 1u;
}

// the bits a comb adds on its axis, bit_length(n - 1); 0 and 1 add none
static unsigned long long engine_residual_comb_bits(unsigned int length)
{
    unsigned long long bits = 0ULL;
    for (unsigned int value = (length >= 2u) ? (length - 1u) : 0u; value != 0u; value >>= 1u)
    {
        bits += 1ULL;
    }
    return bits;
}

// An odd sum of the smooth order and the n - 1 of the comb puts the residual half a voxel before the voxel of its lane.
// The call lets that through only where the request gives the place to report it.
static int engine_residual_placed(const unsigned int smooth_orders[ENGINE_AXES], const unsigned int comb[ENGINE_AXES],
                                  int *const *offset_halves, EngineError *error)
{
    unsigned int odd = 0u;
    for (unsigned int axis = 0u; axis < ENGINE_AXES; axis += 1u)
    {
        odd |= engine_residual_half(smooth_orders, comb, axis);
    }
    return ENGINE_CHECK((odd == 0u) || (*offset_halves != EMBED_NULL), offset_halves, error, ENGINE_ERROR_REQUEST);
}

// the place of the residual on each axis in half voxels, which the call writes after it makes the residual
static void engine_residual_offset(const unsigned int smooth_orders[ENGINE_AXES], const unsigned int comb[ENGINE_AXES],
                                   int *offset_halves)
{
    for (unsigned int axis = 0u; (offset_halves != EMBED_NULL) && (axis < ENGINE_AXES); axis += 1u)
    {
        // a parity is 0 or 1, which re-signs to int exactly
        offset_halves[axis] = -(int)engine_residual_half(smooth_orders, comb, axis);
    }
}

extern "C" long engine_residual(const EngineResidualRequest *request, const unsigned int **device_residual)
{
    if ((request == EMBED_NULL) || (request->error == EMBED_NULL))
    {
        return ENGINE_ERROR;
    }
    EngineError *const error = request->error;
    if (!ENGINE_CHECK(device_residual != EMBED_NULL, &device_residual, error, ENGINE_ERROR_REQUEST))
    {
        return ENGINE_ERROR;
    }
    *device_residual = EMBED_NULL;
    const int valid = ENGINE_CHECK(request->volume != EMBED_NULL, &request->volume, error, ENGINE_ERROR_REQUEST) &&
                      ENGINE_CHECK((request->depth != 0u) && (request->height != 0u) && (request->width != 0u),
                                   &request->depth, error, ENGINE_ERROR_REQUEST) &&
                      engine_residual_placed(request->smooth_orders, request->comb, &request->offset_halves, error);
    if (valid == 0)
    {
        return ENGINE_ERROR;
    }
    const unsigned long long plane_voxels = (unsigned long long)request->height * request->width;
    const unsigned long long voxels = (plane_voxels <= 0xFFFFFFFFULL) ? (plane_voxels * request->depth) : 0ULL;
    const unsigned int limbs = (request->limbs != 0u) ? request->limbs : ENGINE_RESIDUAL_LIMBS;
    const int proving = (request->unit_sweep == ENGINE_RESIDUAL_BOTH_PROVED) ? 1 : 0;
    const int sized = ENGINE_CHECK((voxels != 0ULL) && (voxels <= (0xFFFFFFFFULL / ENGINE_RESIDUAL_LIMBS)),
                                   &request->depth, error, ENGINE_ERROR_REQUEST) &&
                      ENGINE_CHECK(limbs <= ENGINE_RESIDUAL_LIMBS, &request->limbs, error, ENGINE_ERROR_REQUEST) &&
                      engine_residual_key(request, limbs);
    if (sized == 0)
    {
        return ENGINE_ERROR;
    }
    EngineResidualResident *const resident = &s_residual_resident;
    int steps_succeeded =
        engine_residual_cells_reserve((embed_word)voxels, limbs, proving, error) &&
        ENGINE_CHECK(tessera_job_crossed_into(resident->volume, request->volume, voxels * EMBED_SIZEOF(unsigned short)),
                     resident->volume, error, ENGINE_ERROR_RESOURCE);
    Atom atom;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &atom, .bytes = EMBED_SIZEOF(atom), .val = 0);
    atom.lanes = resident->volume;
    atom.depth = request->depth;
    atom.height = request->height;
    atom.width = request->width;
    CycleRunRequest cycle_request;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &cycle_request, .bytes = EMBED_SIZEOF(cycle_request), .val = 0);
    cycle_request.key = resident->key;
    cycle_request.atoms = &atom;
    cycle_request.count = 1ULL;
    cycle_request.limbs = limbs;
    cycle_request.device_out = resident->residual;
    cycle_request.error = error;
    UnitSweepRequest sweep_request;
    engine_residual_sweep_of(request, &sweep_request);
    sweep_request.device_volume = resident->volume;
    sweep_request.limbs = limbs;
    sweep_request.device_out = (proving != 0) ? resident->check : resident->residual;
    sweep_request.error = error;
    const int key_runs = (request->unit_sweep != ENGINE_RESIDUAL_BY_UNIT_SWEEP) ? 1 : 0;
    const int sweep_runs = (request->unit_sweep != ENGINE_RESIDUAL_BY_KEY) ? 1 : 0;
    steps_succeeded = steps_succeeded && ENGINE_STATUS_CHECK(!platform_device_waited(), resident->volume, error);
    const unsigned long long key_started = engine_clock_microseconds();
    steps_succeeded = steps_succeeded &&
                      ((key_runs == 0) ||
                       (ENGINE_CHECK(cycle_run(&cycle_request) == 1L, resident->key, error, ENGINE_ERROR_RESOURCE) &&
                        ENGINE_STATUS_CHECK(!platform_device_waited(), resident->residual, error)));
    const unsigned long long sweep_started = engine_clock_microseconds();
    steps_succeeded =
        steps_succeeded &&
        ((sweep_runs == 0) || (ENGINE_CHECK(unit_sweep_residual(&sweep_request) == 0L, sweep_request.device_out, error,
                                            ENGINE_ERROR_RESOURCE) &&
                               ENGINE_STATUS_CHECK(!platform_device_waited(), sweep_request.device_out, error)));
    const unsigned long long sweep_finished = engine_clock_microseconds();
    unsigned long long differing_lanes = 0ULL;
    const UnitSweepComparison comparison = {
        resident->residual, resident->check, voxels, limbs, &differing_lanes, error};
    steps_succeeded =
        steps_succeeded && ((proving == 0) || ENGINE_CHECK(unit_sweep_lanes_compare(&comparison) == 0L, resident->check,
                                                           error, ENGINE_ERROR_RESOURCE));
    if (steps_succeeded && (proving != 0))
    {
        s_residual_results.proved_frames += 1ULL;
        s_residual_results.differing_frames += (differing_lanes != 0ULL) ? 1ULL : 0ULL;
        s_residual_results.differing_lanes += differing_lanes;
        steps_succeeded = ENGINE_CHECK(differing_lanes == 0ULL, resident->check, error, ENGINE_ERROR_LOGIC);
    }
    if (steps_succeeded == 0)
    {
        engine_residual_free();
        return ENGINE_ERROR;
    }
    s_residual_results.frames += 1ULL;
    s_residual_results.key_microseconds += (key_runs != 0) ? (sweep_started - key_started) : 0ULL;
    s_residual_results.sweep_microseconds += (sweep_runs != 0) ? (sweep_finished - sweep_started) : 0ULL;
    engine_residual_offset(request->smooth_orders, request->comb, request->offset_halves);
    *device_residual = resident->residual;
    return 0L;
}

// the words of the planes, or of their residual, grown as engine_residual_cell_reserve takes a buffer
static int engine_residual_planes_grow(unsigned int **words, embed_word *capacity, embed_word wanted,
                                       EngineError *error)
{
    void *cell = *words;
    const int ok = engine_residual_cell_reserve(&cell, capacity, wanted, EMBED_SIZEOF(unsigned int), error);
    // Explicit cast reads the cell as the words that it holds
    *words = (unsigned int *)cell;
    return ok;
}

// the bits of the residual of the planes, its sign among them
static unsigned long long engine_residual_planes_bits(const EngineResidualPlanesRequest *request)
{
    unsigned long long residual_bits = (unsigned long long)request->input_bits + 1ULL;
    for (unsigned int axis = 0u; axis < ENGINE_AXES; axis += 1u)
    {
        residual_bits += (unsigned long long)request->smooth_orders[axis] + request->background_orders[axis] +
                         engine_residual_comb_bits(request->comb[axis]);
        for (unsigned int spacing = 0u; spacing < ENGINE_SPACINGS; spacing += 1u)
        {
            residual_bits += 2ULL * ((unsigned long long)request->smooth_spaced[axis][spacing] +
                                     request->background_spaced[axis][spacing]);
        }
    }
    return residual_bits;
}

// the unit sweep's request for the planes at `planes`, its limbs and its output not yet set
static void engine_residual_planes_sweep_of(const EngineResidualPlanesRequest *request, const unsigned int *planes,
                                            UnitSweepRequest *sweep)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = sweep, .bytes = EMBED_SIZEOF(*sweep), .val = 0);
    sweep->device_planes = planes;
    sweep->input_bits = request->input_bits;
    sweep->depth = request->depth;
    sweep->height = request->height;
    sweep->width = request->width;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = sweep->smooth_orders, .src = request->smooth_orders,
               .bytes = EMBED_SIZEOF(sweep->smooth_orders));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = sweep->background_orders, .src = request->background_orders,
               .bytes = EMBED_SIZEOF(sweep->background_orders));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = sweep->comb, .src = request->comb, .bytes = EMBED_SIZEOF(sweep->comb));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = sweep->smooth_spaced, .src = request->smooth_spaced,
               .bytes = EMBED_SIZEOF(sweep->smooth_spaced));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = sweep->background_spaced, .src = request->background_spaced,
               .bytes = EMBED_SIZEOF(sweep->background_spaced));
}

extern "C" unsigned long long engine_residual_planes_bytes(const EngineResidualPlanesRequest *request)
{
    const unsigned long long voxels = (unsigned long long)request->depth * request->height * request->width;
    if ((voxels == 0ULL) || (request->input_bits == 0u))
    {
        return 0ULL;
    }
    const unsigned long long input_limbs = ((unsigned long long)request->input_bits + 31ULL) / 32ULL;
    const unsigned long long residual_limbs = (engine_residual_planes_bits(request) + 31ULL) / 32ULL;
    // the count of the sweep reads that it takes planes, and not the planes. A word of this call thus names them
    const unsigned int named = 0u;
    UnitSweepRequest sweep;
    engine_residual_planes_sweep_of(request, &named, &sweep);
    return platform_cell_bytes(voxels * input_limbs * EMBED_SIZEOF(unsigned int)) +
           platform_cell_bytes(voxels * residual_limbs * EMBED_SIZEOF(unsigned int)) + unit_sweep_bytes(&sweep);
}

extern "C" long engine_residual_planes(const EngineResidualPlanesRequest *request, const unsigned int **device_residual,
                                       unsigned int *limbs)
{
    if ((request == EMBED_NULL) || (request->error == EMBED_NULL))
    {
        return ENGINE_ERROR;
    }
    EngineError *const error = request->error;
    if (!ENGINE_CHECK((device_residual != EMBED_NULL) && (limbs != EMBED_NULL), &device_residual, error,
                      ENGINE_ERROR_REQUEST))
    {
        return ENGINE_ERROR;
    }
    *device_residual = EMBED_NULL;
    *limbs = 0u;
    const unsigned long long residual_bits = engine_residual_planes_bits(request);
    const unsigned long long plane_voxels = (unsigned long long)request->height * request->width;
    const unsigned long long voxels = (plane_voxels <= 0xFFFFFFFFULL) ? (plane_voxels * request->depth) : 0ULL;
    const unsigned long long residual_limbs = (residual_bits + 31ULL) / 32ULL;
    const unsigned long long input_limbs = ((unsigned long long)request->input_bits + 31ULL) / 32ULL;
    const int valid =
        ENGINE_CHECK(request->planes != EMBED_NULL, &request->planes, error, ENGINE_ERROR_REQUEST) &&
        ENGINE_CHECK(request->input_bits != 0u, &request->input_bits, error, ENGINE_ERROR_REQUEST) &&
        ENGINE_CHECK((voxels != 0ULL) && (voxels <= 0xFFFFFFFFULL), &request->depth, error, ENGINE_ERROR_REQUEST) &&
        ENGINE_CHECK(residual_limbs <= (0xFFFFFFFFULL / 32ULL), request->background_orders, error,
                     ENGINE_ERROR_REQUEST) &&
        engine_residual_placed(request->smooth_orders, request->comb, &request->offset_halves, error);
    EngineResidualPlanesResident *const resident = &s_residual_planes_resident;
    int ok =
        valid &&
        engine_residual_planes_grow(&resident->planes, &resident->plane_words, (embed_word)(voxels * input_limbs),
                                    error) &&
        engine_residual_planes_grow(&resident->residual, &resident->residual_words,
                                    (embed_word)(voxels * residual_limbs), error) &&
        ENGINE_CHECK(tessera_job_crossed_into(resident->planes, request->planes,
                                              (unsigned long long)voxels * input_limbs * EMBED_SIZEOF(unsigned int)),
                     resident->planes, error, ENGINE_ERROR_RESOURCE);
    UnitSweepRequest sweep_request;
    engine_residual_planes_sweep_of(request, resident->planes, &sweep_request);
    // The check above holds the limbs at or below 2^32 / 32. They narrow to unsigned int exactly
    sweep_request.limbs = (unsigned int)residual_limbs;
    sweep_request.device_out = resident->residual;
    sweep_request.error = error;
    const unsigned long long sweep_started = engine_clock_microseconds();
    ok = ok &&
         ENGINE_CHECK(unit_sweep_residual(&sweep_request) == 0L, sweep_request.device_out, error,
                      ENGINE_ERROR_RESOURCE) &&
         ENGINE_STATUS_CHECK(!platform_device_waited(), resident->residual, error);
    if (ok == 0)
    {
        return ENGINE_ERROR;
    }
    s_residual_results.frames += 1ULL;
    s_residual_results.sweep_microseconds += engine_clock_microseconds() - sweep_started;
    engine_residual_offset(request->smooth_orders, request->comb, request->offset_halves);
    *device_residual = resident->residual;
    *limbs = sweep_request.limbs;
    return 0L;
}

static EngineBodiesResults s_bodies_results;

extern "C" long engine_frame_bodies(const EngineBodiesRequest *request, EngineLeaves *leaves)
{
    if ((request == EMBED_NULL) || (request->error == EMBED_NULL))
    {
        return ENGINE_ERROR;
    }
    EngineError *const error = request->error;
    if (ENGINE_CHECK(leaves != EMBED_NULL, &leaves, error, ENGINE_ERROR_REQUEST) == 0)
    {
        engine_error_frame(error);
        engine_error_latch(error);
        return ENGINE_ERROR;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = leaves, .bytes = EMBED_SIZEOF(*leaves), .val = 0);
    const unsigned int *device_residual = EMBED_NULL;
    EngineResidualRequest residual = request->residual;
    residual.error = error;
    if (ENGINE_CHECK(engine_residual(&residual, &device_residual) == 0L, &request->residual, error,
                     ENGINE_ERROR_REQUEST) == 0)
    {
        engine_error_frame(error);
        engine_error_latch(error);
        return ENGINE_ERROR;
    }
    unsigned int level_code = 0u;
    unsigned int proven = 0u;
    MaxTreeObjectsRequest objects;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &objects, .bytes = EMBED_SIZEOF(objects), .val = 0);
    objects.error = error;
    objects.device_residual = device_residual;
    objects.depth = request->residual.depth;
    objects.height = request->residual.height;
    objects.width = request->residual.width;
    objects.capacity = request->capacity;
    objects.bodies = request->bodies;
    objects.labels = request->labels;
    objects.positive_words = request->positive_words;
    objects.level_code = &level_code;
    objects.proof_count = &proven;
    const long count = max_tree_objects(&objects);
    const int grown =
        (count >= 0L) && ENGINE_CHECK(grow_leaves(request->bodies, (unsigned int)count, leaves, error) != GROW_ERROR,
                                      leaves, error, ENGINE_ERROR_REQUEST);
    if (grown == 0)
    {
        engine_error_frame(error);
        engine_error_latch(error);
        return ENGINE_ERROR;
    }
    s_bodies_results.frames += 1ULL;
    s_bodies_results.proven += (unsigned long long)proven;
    s_bodies_results.bodies += (unsigned long long)count;
    s_bodies_results.levels += (unsigned long long)level_code;
    return count;
}

extern "C" void engine_bodies_results(EngineBodiesResults *results)
{
    *results = s_bodies_results;
}

extern "C" void engine_residual_results(EngineResidualResults *results)
{
    *results = s_residual_results;
}

extern "C" void engine_group_voxels(const EngineGroupRequest *request)
{
    grow_group_voxels(request);
}
