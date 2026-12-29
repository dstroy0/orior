# Engine plan

The language gnascor is in [gnascor.md](https://github.com/dstroy0/verto/blob/main/theory/workbooks/transpiler/gnascor.md) of verto. The map `L*`, the
types of the k-files and the method of the query protocol are in [protocol_plan.md](https://github.com/dstroy0/LStar/blob/main/theory/workbooks/Lstar_protocol/protocol_plan.md) of LStar.

Finished work lives in the engine table, `theory/workbooks/engine/engine_table.md`. What this page holds is open.

## Functions on every part

**The engine asks the part and builds the code that answers.** No `.g`, no `.gsm` and no gnascor is between a
function and the part that runs it.

**Tessera is the boundary between host and device.** Each process that crosses it shows its identity there: its
Merkle DAG ID, the seal over its contents. Tessera knows each process. Device code never calls the operating
system. A request for a file, a socket, a process or a clock goes through tessera, and the host answers it.

**The transpiler emits the device code.** It builds a program from any form that `L*` learned for a part. The
program can do anything that part can do, with branches and loops wherever the part has the forms. The record
machine's straight-line program is one type of emitted program and not the limit on them.

**Every function is in every container.** `c/`, `cu/` and `python/` are one container per host entry point, and
every function is in all three under one name (`TREE_LAYOUT_PLAN.md`). Nobody ports by hand a function that a container
lacks. The engine emits it for the part of that container, and holds it 1:1 against the original: the same inputs
and the same answers. A function that calls the operating system reaches every container through tessera. The engine
emits the part of it that computes, and the call crosses at tessera.

The engine table (M24, item 14) files the parts of this that exist. They are the loop asked of the part, the
read-back with no disassembler, and the branch distance.

**When an ask fails, the ask is the problem.** The ruleset defines itself, and an ask that cannot find the answer
bounded the question somewhere. Ask the same small problem again, with that bound found and taken out.

## How this is worked

Build the compiler and run it live. A test that takes forty minutes is not a development cycle. Do not run
it. The device is the first target because it is the hard one; every other language falls out of a compiler that
works there.

**A check runs once, at the end of a piece of work.** Not during the work, and not again until something that it
reads changes.

## Open

1. **The device engine and this plan disagree where the list below says.** The check reads each file of
   `src/cu/engine`, `src/cu/transpiler`, `src/cu/types` and `includes`. It also reads the bootstrap, codegen,
   cubin, emit and interface folders of `src/cu/transpiler`. Each meets this plan, `gnascor.md`, the engine table
   and the query protocol table. `src/cu/types`, `includes` and the host qasm meet
   the other engines. Each entry gets a fix in the code or in the document that it contradicts.
   - Named here and not built, or built and not called.
     - The run channel. `run_channel.h` declares `run_channel_open`, `run_channel_ask`, `run_channel_close` and
       `run_channel_carrier`, and nothing defines one of them. `tessera_run` defines a `run_channel_open` and a
       `run_channel_close` that take other arguments. The channel written under these names cannot link beside it.
     - No ask reaches a target. `query_put`, `query_order_put` and the sweeps run on the host alone.
     - `period_read` is not the stride's source: `bus_enum` reads the stride off the types alone.
     - `engine_lattice_bits` has no caller, and the noise root box is priced only where a caller passes a cost.
     - `max_tree_probe_levels`, `max_tree_nodes`, `max_tree_pairs` and `max_tree_overlap_sums` are called by tests
       alone. `max_tree_slide` and `max_tree_overlap` are called only from `slide_score.cu`, which nothing builds.
     - The device tower runs 5/3 alone. A named lifting ruleset reaches the record floors and not `tower_lift`.
     - No engine route calls `sass_assemble`, `cubin_write`, `cubin_safe` or `sass_target`. The cubin path is reached
       from `utils/test` and `utils/maint` alone.
     - `crc.h`'s `CRC_TABLE_DEVICE`, `CRC_ADVANCE_DEVICE`, `crc_pixel`, `crc_apply`, `crc_finish` and its segment
       constants have no caller.
   - Against the method or the engine's boundary.
     - The engine and the transpiler include each other. `engine_internal.h` and `cycle_shared.h` include
       `codegen_device.h`, `asm_printer.h`, `c_target.h` and `ptx_target.h`; `asm_printer_internal.h` includes the
       engine's cycle, keymath and key_schedule; `EngineModule` names QASM and INTERFACE. No module reaches another.
     - Numbers written into the machine: the noise detector's bins and windows from one data set's transfer curve in
       `compression_table.md`; the Rice block, `k` width and escape; the tessera and qasm job times.
     - `tessera_core_wants` reserves the more of located plus declared and the retained peak, the rule the scheduler
       document says is not approved. `tessera_core_remember` retains the last run's peak and not the max: one light
       run lowers the next reservation.
     - `EngineModule` of export has no number for `body_overlap`, `heaviest_matching`, `shift_agreement`,
       `climb_machine` and `schedule`. Their errors carry the number of the engine, and the site is a line of the
       source at `execaddr`. orior and render retain their own house style. `container_write`, `container_layout` and
       `sass_assemble` give their reasons by `printf`.
     - Two files pass 900 lines: `max_tree.c` 958 and `code_generator.cu` 938.
   - Documents the tree contradicts.
     - CRC-64 guards `EngineProgramBlock`, the `.oapx` and the `.bapx`; the seal guards the `.kcr`.
       `compression_tower.md`'s byte table for 44b6_0113de3b positions a CRC-64 word in the `.kcr`, and the table is
       mended by measuring that file again.

2. **Not proved.** Of the 56 suites of the matrix, 42 hold each check on the current tree:
   - daemon, web_check, interface, interface_sass, interface_ptx, ruleset_read, cubin_safe, record_host, record_c;
   - codegen_device, engine_c, exact_divide, exact_transform, max_tree, period, python_period;
   - python_periodic_energy, double_fields, obsignatio, qasm, record_sum, vhdl_construction_set, record_bitwise;
   - record_coherence, record_divide, record_gaussian, record_guide, record_lane, record_speed, record_order;
   - record_table (16 checks), record_tower (210 checks), and the four parts of record_boundary;
   - the C builds of bitwise, coherence, divide, gaussian, guide and lane.

   record_boundary has parts of one suite each, named by `RECORD_BOUNDARY_PART`. Each part draws from its own seed,
   and writes its lines as it ends. Its parts are `written`, `read_off`, `top` and `counted_forward`
   together (50 checks), `floors`, `counted_inverse` (8) and `redundant` (16). `floors` holds the 1992-step program whose PTX frame passes the
   stack limit. NVRTC compiles its C source in 934 s once, and the cache holds the cubin after. The C builds of the
   four parts of record_boundary have not run.

   10 have no result:
   - record_vhdl, and the C pairs of speed, table, tower and order;
   - residual_odd, shift_agreement_reserve, tessera_device, tower_edge and unit_sweep_planes.

   The C build of order writes a 12293-step program as 17 MB of C source in one function. The compiler of the host
   does not finish it inside the 1800 s of the harness.

   interface_sass puts its asks against the machine file in the tree: 116 checks, 1 failed. Each question names the
   relations of the machine file, and goes to the part in each form that writes it. 47 of the 49 forms go, and the two
   others hold no place for the words. 88 of the 89 questions answer as each says.

   The assembler writes again each
   place of a kernel that the machine file names. 26 of the 27 kernels then answer as the toolchain's did. The 27th,
   wide_div, calls the division of the toolchain, and the suite keeps it from the part.

   The question that fails is `ladder.at_max` in the form `0x0800000700067210 0x000fc8000791e106`. The form is an add,
   and its answer is the carry. It reads R6 as its third source and writes R6, and its text names no R6. The learner
   asks such a form again with R6 loaded, and the line stays until a live run asks it.

   Each cubin of the suite goes to the part through the run channel. The vendor reads its code first. The carrier
   `orior_cubin_run` then gates it, holds its launch to a bound, and reads the fault telemetry after it. The count in
   the parameters is the count of threads, 256. No run of the suite gives a result through the channel yet.

   With `SASS_LEARN` set, it learns the machine again through the disassembler, bit by bit. It then prints nothing
   that the harness sees for more than 1800 s, and the harness ends it.

   It alone puts on the part cubins that our own assembler wrote, and the host reads each one first. `cubin_safe`
   (`LStar/src/cu/transpiler/vendor_bin_layouts/nvidia/cubin_safe.h`, `LStar/src/cu/transpiler/vendor_bin_layouts/nvidia/cubin_safe/`) holds each instruction that a kernel reaches:
   - to the safe scheduler word;
   - to no branch and no wait;
   - to one instruction at max that no form holds;
   - to an EXIT that each thread takes.

   Both `orior_cubin_run` and `interface_sass_probe` refuse a cubin that breaks a rule before the driver sees it.
   `LStar/src/cu/transpiler/vendor_bin_layouts/nvidia/scaffolding/cubin_safe_check.sh` holds the gate to one case a rule,
   15 checks, 0 failed. `learn turns` puts each turned bit of a form to the part through the gate. It skips a bit
   whose key holds a branch or a wait before it reaches the part. A loop ask branches by its nature. The suite keeps
   it from the part until a rule says when a loop ends.

3. **One function of 132 runs on the device.** `deps/base/includes/base/exact_types/integerfloats/double_fields/double_fields.cu` holds
    `double_fields.c`'s four functions as one record program, encoded, arranged and loaded by the calls
    `engine_record_encode` makes, swept on the device and run on the host. `double_fields_test.cu` holds it 1:1
    against the C on 4110 lanes, the edges of a double and 4096 drawn words, with merges past every mask: the
    device equals the host word for word, both equal the C on every lane, and a mask one short fails 2049 lanes
    of the exponent and 2056 of the merge. The program is written from the C by hand, and deriving a function's
    program from the function is not built. The record program reaches the part through NVRTC and nvJitLink,
    scaffolding until the channel in Open 1 of the query protocol table carries it. The other 131 functions that compute and the 47 that call
    the operating system are rows in `TREE_LAYOUT_PLAN.tsv`, listed by
    `utils/maint/engine/tree_layout_check.py --write`.

## Pending Doug

## Roles
- Theorist writes the engine table and posits. Send it every hash and measured number.
