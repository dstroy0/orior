// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// qasm_run.cu: the sweep, the run and the job
#include "../../../includes/platform/platform.h"
#include "../../../includes/platform/platform_device.h"
#include "../../../src/cu/engine/engine_note.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "qasm_device_internal.h"

// one gate: its index, its program's sweep, and the outputs narrowed back into the state
static int qasm_sweep(QasmSpace *space, const QasmProgram *programs, const QasmGate *gate, EngineError *error)
{
    const QasmProgram *const program = &programs[gate->type - 1u];
    const unsigned int members = qasm_gate_members(gate);
    unsigned int records[QASM_PAIR_ROWS * QASM_PAIR_ROW_LIMBS];
    unsigned int *const gate_records =
        (gate->type == QASM_GATE_PAIR) ? space->pair_rows
                                       : ((gate->type == QASM_GATE_DIAGONAL) ? space->diagonal_entries : space->phases);
    const size_t record_bytes = (gate->type == QASM_GATE_PAIR)
                                    ? (QASM_PAIR_ROWS * QASM_PAIR_ROW_LIMBS * sizeof(unsigned int))
                                    : (QASM_DIAGONAL_ENTRIES * QASM_DIAGONAL_ENTRY_LIMBS * sizeof(unsigned int));
    const unsigned long long lanes = space->lanes;
    const unsigned int out_limbs = program->layout.out_limbs;
    if (space->on_host != 0)
    {
        if (gate->type != QASM_GATE_PERMUTE)
        {
            qasm_gate_records(gate, records);
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = gate_records, .src = records, .bytes = record_bytes);
        }
        for (unsigned long long lane = 0ULL; lane < lanes; lane += 1ULL)
        {
            qasm_lane_index(gate, lane, &space->index[lane * members]);
        }
        CycleRecordHostRequest run;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &run, .bytes = sizeof(run), .val = 0);
        run.layout = &program->layout;
        run.in[0] = space->state;
        run.bodies[0] = lanes;
        run.in[members - 1u] = gate_records;
        run.bodies[members - 1u] = qasm_gate_bodies(gate);
        if (members == 3u)
        {
            run.in[1] = space->state;
            run.bodies[1] = lanes;
        }
        run.index = space->index;
        run.count = lanes;
        run.out = space->out;
        run.error = error;
        if (!QASM_CHECK(cycle_record_run_host(&run) != CYCLE_ERROR, gate, error, ENGINE_ERROR_LOGIC))
        {
            return 0;
        }
        int fits = 1;
        for (unsigned long long lane = 0ULL; lane < lanes; lane += 1ULL)
        {
            fits &= qasm_repack_lane(space->out, out_limbs, program->out_offset[0], program->out_bits[0],
                                     program->out_offset[1], program->out_bits[1], lane, (long long *)space->state);
        }
        return QASM_CHECK(fits != 0, gate, error, ENGINE_ERROR_LOGIC);
    }
    if (gate->type != QASM_GATE_PERMUTE)
    {
        qasm_gate_records(gate, records);
        if (!QASM_STATUS_CHECK(!platform_device_crossed_into(gate_records, records, record_bytes), gate_records, error))
        {
            return 0;
        }
    }
    PLATFORM_DEVICE_LAUNCH(qasm_index_kernel, qasm_blocks(lanes), QASM_BLOCK, 0u, *gate, lanes, members, space->index);
    if (!QASM_STATUS_CHECK(!platform_device_waited(), space->index, error))
    {
        return 0;
    }
    CycleRecordRunRequest run;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &run, .bytes = sizeof(run), .val = 0);
    run.record = program->record;
    run.device_in[0] = space->state;
    run.bodies[0] = lanes;
    run.device_in[members - 1u] = gate_records;
    run.bodies[members - 1u] = qasm_gate_bodies(gate);
    if (members == 3u)
    {
        run.device_in[1] = space->state;
        run.bodies[1] = lanes;
    }
    run.device_index = space->index;
    run.count = lanes;
    run.device_out = space->out;
    run.error = error;
    if (cycle_record_run(&run) == CYCLE_ERROR)
    {
        engine_error_frame(error);
        return 0;
    }
    PLATFORM_DEVICE_LAUNCH(qasm_repack_kernel, qasm_blocks(lanes), QASM_BLOCK, 0u, space->out, out_limbs,
                           program->out_offset[0], program->out_bits[0], program->out_offset[1], program->out_bits[1],
                           lanes, (long long *)space->state, space->overflow);
    return QASM_STATUS_CHECK(!platform_device_waited(), space->out, error);
}

// the probabilities swept, read to the host in chunks, and tallied
static int qasm_probabilities(QasmSpace *space, const QasmProgram *program, QasmResults *results, EngineError *error)
{
    const unsigned long long lanes = space->lanes;
    const unsigned int limbs = program->layout.out_limbs;
    const unsigned int bits = program->out_bits[0];
    if (!QASM_CHECK((program->out_offset[0] == 0u) && (limbs == 4u) && (bits <= 128u) && (bits > 64u), program, error,
                    ENGINE_ERROR_LOGIC))
    {
        return 0;
    }
    if (space->on_host != 0)
    {
        CycleRecordHostRequest run;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &run, .bytes = sizeof(run), .val = 0);
        run.layout = &program->layout;
        run.in[0] = space->state;
        run.bodies[0] = lanes;
        run.count = lanes;
        run.out = space->out;
        run.error = error;
        if (!QASM_CHECK(cycle_record_run_host(&run) != CYCLE_ERROR, space, error, ENGINE_ERROR_LOGIC))
        {
            return 0;
        }
        qasm_results_lanes(results, space->out, limbs, bits, 0ULL, lanes);
        return 1;
    }
    CycleRecordRunRequest run;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &run, .bytes = sizeof(run), .val = 0);
    run.record = program->record;
    run.device_in[0] = space->state;
    run.bodies[0] = lanes;
    run.count = lanes;
    run.device_out = space->out;
    run.error = error;
    if (cycle_record_run(&run) == CYCLE_ERROR)
    {
        engine_error_frame(error);
        return 0;
    }
    const unsigned long long chunk = (lanes < QASM_CHUNK_LANES) ? lanes : QASM_CHUNK_LANES;
    unsigned int *const staging = (unsigned int *)platform_cell_taken((size_t)(chunk * limbs * sizeof(unsigned int)),
                                                                      platform_place_g_program_owner, 0);
    if (!QASM_CHECK(staging != NULL, space, error, ENGINE_ERROR_RESOURCE))
    {
        return 0;
    }
    int ok = 1;
    for (unsigned long long first = 0ULL; ok && (first < lanes); first += chunk)
    {
        const unsigned long long count = ((lanes - first) < chunk) ? (lanes - first) : chunk;
        ok = QASM_STATUS_CHECK(!platform_device_crossed_out(staging, &space->out[first * limbs],
                                                            (size_t)(count * limbs * sizeof(unsigned int))),
                               staging, error);
        if (ok)
        {
            qasm_results_lanes(results, staging, limbs, bits, first, count);
        }
    }
    platform_cell_released(staging, platform_place_g_program_owner);
    return ok;
}

long qasm_run(const QasmRunRequest *request, QasmOutcome *outcome)
{
    if ((request == NULL) || (request->error == NULL))
    {
        return QASM_ERROR;
    }
    EngineError *const error = request->error;
    const QasmCircuit *const circuit = request->circuit;
    if (!QASM_CHECK((outcome != NULL) && (circuit != NULL) && (circuit->qubits != 0u) &&
                        (circuit->qubits <= QASM_QUBITS_MAX) && (circuit->measured != 0u) &&
                        ((circuit->gate_count == 0u) || (circuit->gates != NULL)),
                    request, error, ENGINE_ERROR_REQUEST))
    {
        return QASM_ERROR;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = outcome, .bytes = sizeof(*outcome), .val = 0);
    const unsigned long long started = platform_clock_ns();
    const int on_host = (request->on_host != 0) ? 1 : 0;
    QasmProgram programs[QASM_PROGRAMS];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = programs, .bytes = sizeof(programs), .val = 0);
    int ok = 1;
    for (unsigned int which = 0u; ok && (which < QASM_PROGRAMS); which += 1u)
    {
        ok = qasm_program_load(&programs[which], which, on_host, error);
    }
    QasmSpace space;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &space, .bytes = sizeof(space), .val = 0);
    ok = ok && qasm_space_reserve(&space, circuit, on_host, error);
    for (unsigned int gate = 0u; ok && (gate < circuit->gate_count); gate += 1u)
    {
        ok = qasm_sweep(&space, programs, &circuit->gates[gate], error);
    }
    if (ok && (on_host == 0))
    {
        unsigned int overflow = 1u;
        ok = QASM_STATUS_CHECK(!platform_device_waited(), space.state, error) &&
             QASM_STATUS_CHECK(!platform_device_crossed_out(&overflow, space.overflow, sizeof(overflow)),
                               space.overflow, error) &&
             QASM_CHECK(overflow == 0u, space.overflow, error, ENGINE_ERROR_LOGIC);
    }
    if (ok && (request->state_out != NULL))
    {
        const size_t bytes = (size_t)(space.lanes * QASM_STATE_LIMBS * sizeof(unsigned int));
        if (on_host != 0)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = request->state_out, .src = space.state, .bytes = bytes);
        }
        else
        {
            ok = QASM_STATUS_CHECK(!platform_device_crossed_out(request->state_out, space.state, bytes),
                                   request->state_out, error);
        }
    }
    QasmResults results;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &results, .bytes = sizeof(results), .val = 0);
    results.circuit = circuit;
    for (unsigned int qubit = 0u; qubit < circuit->qubits; qubit += 1u)
    {
        if (circuit->measure[qubit] != 0u)
        {
            results.measured_qubit[results.measured_count] = qubit;
            results.measured_count += 1u;
        }
    }
    results.full = (results.measured_count == circuit->qubits);
    if (ok && (results.full == 0))
    {
        results.bins = (QasmWide *)platform_cell_cleared((size_t)(1ULL << results.measured_count), sizeof(QasmWide),
                                                         platform_place_g_program_owner, 0);
        ok = QASM_CHECK(results.bins != NULL, &results, error, ENGINE_ERROR_RESOURCE);
    }
    ok = ok && qasm_probabilities(&space, &programs[QASM_PROGRAM_PROBABILITY], &results, error);
    if (ok && (results.full == 0))
    {
        for (unsigned long long bin = 0ULL; bin < (1ULL << results.measured_count); bin += 1ULL)
        {
            qasm_top_two(&results.top, &results.bins[bin], bin);
        }
    }
    if (ok)
    {
        qasm_outcome_close(&results, outcome);
        outcome->sweeps = circuit->gate_count + 1u;
        outcome->lanes = space.lanes;
    }
    platform_cell_released(results.bins, platform_place_g_program_owner);
    qasm_space_release(&space);
    for (unsigned int which = 0u; which < QASM_PROGRAMS; which += 1u)
    {
        qasm_program_release(&programs[which]);
    }
    outcome->microseconds = (platform_clock_ns() - started) / 1000ULL;
    if (!ok)
    {
        engine_error_frame(error);
        return QASM_ERROR;
    }
    return 0L;
}

// ---------------------------------------------------------------------------------------------------------------
// the tessera job

static int qasm_job_daemon(char *path, size_t capacity)
{
    // $TESSERA_DAEMON names the daemon; otherwise it is the tessera_daemon beside this program
    if (platform_environment("TESSERA_DAEMON", path, capacity) > 0ULL)
    {
        return 1;
    }
#if defined(_WIN32)
    const char *const daemon = "tessera_daemon.exe";
#else
    const char *const daemon = "tessera_daemon";
#endif
    // the folder of this program: its path up to the last separator, of either kind
    const size_t length = platform_module_path(path, capacity);
    const char *const slash =
        (length > 0u) ? EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = path, .cap = length, .byte = '/') : NULL;
    const char *const back =
        (length > 0u) ? EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = path, .cap = length, .byte = '\\') : NULL;
    const char *const last = (slash == NULL) ? back : (((back != NULL) && (back > slash)) ? back : slash);
    if (last == NULL)
    {
        return 0;
    }
    // the separator comes at or after the start of the path
    const size_t directory_length = (size_t)(last - path) + 1u;
    const size_t daemon_length =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = daemon, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    if ((directory_length + daemon_length + 1u) > capacity)
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = path + directory_length, .src = daemon, .bytes = daemon_length + 1u);
    return 1;
}

long qasm_job_submit(const unsigned char *request, unsigned long long bytes, unsigned long long declared, QasmJob **job,
                     EngineError *error)
{
    if (error == NULL)
    {
        return QASM_ERROR;
    }
    if (!QASM_CHECK((request != NULL) && (bytes != 0ULL) && (declared != 0ULL) && (job != NULL), request, error,
                    ENGINE_ERROR_REQUEST))
    {
        return QASM_ERROR;
    }
    *job = NULL;
    static char daemon[ENGINE_PATH_CAPACITY];
    PlatformDeviceIdentity properties;
    TesseraJobSubmit submit;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &submit, .bytes = sizeof(submit), .val = 0);
    if (!QASM_CHECK(qasm_job_daemon(daemon, sizeof(daemon)), daemon, error, ENGINE_ERROR_RESOURCE) ||
        !QASM_STATUS_CHECK(!platform_device_identity_read(&properties), &properties, error))
    {
        return QASM_ERROR;
    }
    const ObsignatioSignumRequest signum = {
        request, bytes, NULL, OBSIGNATIO_MODE_HASH, submit.signum.bytes, ENGINE_SIGNUM_BYTES, error};
    if (obsignatio_signum(&signum) != 0L)
    {
        engine_error_frame(error);
        return QASM_ERROR;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = submit.device, .src = properties.uuid, .bytes = TESSERA_DEVICE_BYTES);
#if defined(_WIN32)
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &submit.luid, .src = properties.luid, .bytes = sizeof(submit.luid));
#endif
    submit.declared = declared;
    submit.grace_microseconds = QASM_JOB_RUNNING_MICROSECONDS;
    submit.sweep_microseconds = QASM_JOB_SWEEP_MICROSECONDS;
    submit.idle_microseconds = QASM_JOB_IDLE_MICROSECONDS;
    char override_value[PLATFORM_ENVIRONMENT_PATH_BYTES];
    submit.override_budget =
        (platform_environment("TESSERA_OVERRIDE", override_value, sizeof(override_value)) > 0ULL) ? 1u : 0u;
    submit.daemon_path = daemon;
    submit.error = error;
    TesseraTicket ticket;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &ticket, .bytes = sizeof(ticket), .val = 0);
    TesseraClient *client = NULL;
    if (tessera_job_submit(&submit, &client, &ticket) != 0L)
    {
        engine_error_frame(error);
        return QASM_ERROR;
    }
    if (ticket.over_budget != 0u)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "tessera: the run declares ");
            mmgr_line_decimal(&engine_note.line, declared, 1u);
            mmgr_line_put(&engine_note.line, " bytes over its tracked peak of ");
            mmgr_line_decimal(&engine_note.line, ticket.last_peak, 1u);
            mmgr_line_put(&engine_note.line, "; TESSERA_OVERRIDE=1 admits it");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        const int admitted = (tessera_job_wait(client, &ticket, error) == 0L) && (ticket.lost == 0u);
        if (!admitted)
        {
            if (ticket.lost != 0u)
            {
                {
                    EngineNote engine_note;
                    engine_note_begun(&engine_note);
                    mmgr_line_put(&engine_note.line,
                                  "tessera: the run was reserved past its grace time and lost (ticket in ");
                    mmgr_line_put(&engine_note.line, ticket.lost_path);
                    mmgr_line_put(&engine_note.line, ")");
                    mmgr_line_ch(&engine_note.line, '\n');
                    engine_note_written(&engine_note);
                }
                tessera_job_precalc_saved(client, error);
            }
            QASM_CHECK(0, client, error, ENGINE_ERROR_RESOURCE);
            return QASM_ERROR;
        }
    }
    QasmJob *const new_job = (QasmJob *)platform_cell_cleared(1u, sizeof(QasmJob), platform_place_g_program_owner, 0);
    if (!QASM_CHECK(new_job != NULL, job, error, ENGINE_ERROR_RESOURCE))
    {
        TesseraTicket released;
        tessera_job_release(client, &released, error);
        return QASM_ERROR;
    }
    new_job->client = client;
    new_job->declared = declared;
    *job = new_job;
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "tessera: admitted, ");
        mmgr_line_decimal(&engine_note.line, ticket.granted, 1u);
        mmgr_line_put(&engine_note.line, " bytes reserved");
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
    }
    return 0L;
}

long qasm_job_release(QasmJob *job, EngineError *error)
{
    if ((job == NULL) || (error == NULL))
    {
        return 0L;
    }
    TesseraTicket ticket;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &ticket, .bytes = sizeof(ticket), .val = 0);
    const long released = tessera_job_release(job->client, &ticket, error);
    if (released == 0L)
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "tessera: released, peak ");
        mmgr_line_decimal(&engine_note.line, ticket.last_peak, 1u);
        mmgr_line_put(&engine_note.line, " bytes");
        mmgr_line_put(&engine_note.line, (ticket.last_peak > job->declared) ? ", more than it declared" : "");
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
    }
    platform_cell_released(job, platform_place_g_program_owner);
    return (released == 0L) ? 0L : QASM_ERROR;
}
