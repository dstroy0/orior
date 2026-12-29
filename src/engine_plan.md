# Engine plan

**objective**: compile a program written in gnascor to any language, even one that nobody met before, and prove that
it is the same program everywhere. Where the language is unknown, derive it with questions.

**information is coherence**: the principle behind the name of the k-files. A description at its Kolmogorov
complexity holds no redundancy, every bit of it carries, and no part predicts another. A system at coherence
has that property from the other side: its parts agree and the friction between them is at its floor. Noise
costs and carries nothing. Compression and coherence are one measurement from two directions. Friction is the
direction where a foreign host holds still for a measurement.

**what we know before we meet anything**: relations. `1,1 -> 2` is a relation and is not an addition, because
addition is a definition. Every system that computes agrees about the relation and each defines it its own way.
Arithmetic is the shared ground and the definition is what differs.

**gnascor** is the internal language, `.g` high order and `.gsm` its assembly. It is a design, and programs use
it. Nothing derives it, and its vocabulary does not move.

**`L*`** is the map from gnascor to a target's definitions, and it is the derived part. The compiler emits whole
files of relations in a shuffled order, and a part then cannot tell measurement from work. It runs them, and keeps
the definition that produced the relation.

    .ksc   the relations put and what came back                       derived
    .kdm   the part keyed to operators: every chain, each costed      derived
    .krs   gnascor to this target                                     written or derived

All three may be partly known. A known entry is information and is never thrown away; derivation fills the rest,
and the agreement of the three is the coherence picture.

**the query protocol** is the form of each ask, and it belongs to the transpiler. The query protocol table holds it, each step of it and its open work: [LStar/theory/workbooks/Lstar_protocol/query_protocol_table.md](https://github.com/dstroy0/LStar/blob/main/theory/workbooks/Lstar_protocol/query_protocol_table.md).

Finished work lives in the engine table, `theory/workbooks/engine/engine_table.md`. What this page holds is open.

## File types

    .kcr   Kolmogorov information crystal
    .krs   Kolmogorov information ruleset: one language's forms
    .kcs   Kolmogorov information construction set: what reconstructs information
    .knf   Kolmogorov noise floor
    .kdm   Kolmogorov device map
    .ksc   Kolmogorov system classification
    .klq   Kolmogorov language query
    .klm   Kolmogorov language map
    .kqr   Kolmogorov query record
    .khw   Kolmogorov hardware

Doug names these. Do not add one.

**The name of a file is `<concept or thing>.<filetype>`.** The stem is the concept or thing, and the suffix is its
type. `sass.krs` is how to write SASS and `sm_86.krs` is the ops ruleset for sm_86, grouped with `sm_86.kdm`; `sass.ksc`, `ptx.ksc`
and `avx.ksc` follow the same pattern.

Files with one stem are the set of one member, whatever the stem happens to be. `pair.kdm` and `pair.knf` are a pair's map and that map's floor. `set.kcr`, `set.kcs` and
`set.knf` are one set's crystal, the set that reconstructs it, and its floor. Nothing outside the filename
binds them. No member has to carry each face: a member holds as many as it has answers for.

**`Lstar.klq` is the bridge between languages.** Its stem is `L*`, the map from gnascor to each target. It holds
the questions put across languages, and what came back. That is each pair of forms whose sameness the text leaves
open, and the cases asked. It also holds the verdict: closed as two operations with the witness case, or open with
its count of cases alike.

The form names of the schema are its keys, and they belong to gnascor and to no target. A language attaches to it by
its `.klm`, as `cu.klm` and `sass.klm` do. That is the forms of the language, keyed to the operations that it
answered for, grouped by stem with its other files. A map from one language to another goes through the bridge,
`cu.klm` to `Lstar.klq` to `sass.klm`. A language that nobody met before attaches the same way.

A floor is conceptual and not a fixed quantity. That leaves its definition open to `L*`, and lets each member
carry the floor that its own set needs. Thus the floors of two members are not comparable by default. That is
correct for the fingerprint of one member. Check it before you quote a number across two.

What follows from that is a rule about membership. From the own floor of one member, agreement is not even
symmetric. A member with a fine floor reads a neighbor as different, while the neighbor reads it as the same. At
the coarser of the two floors it is symmetric, and still not transitive. `utils/maint/engine/order_check.py` shows
three members where the first agrees with the second, the second with the third, and the first with neither.

Thus pairwise agreement names no set. The question of which members share a stem has no answer apart from the
order of the asks. A group needs one of two things in writing. One is a representative for each member to meet. The
other is a rule that builds the group and names its anchor member. The rule exists, with its anchor as the
representative (Open 5 of the query protocol table).

**`.kdm` grows to whatever specificity a part needs.** It holds as many answers as it has: a general answer
block, and under it a map that is optimal on one device alone. A driver written by hand is general worst
case, because a person writes it once and cannot write one per device. Nobody writes these. Thus a specific map costs
nothing to keep, and the general block stays as the fallback for a part
with no map yet.

## The method

**All learning goes through the query protocol, and through nothing else.** An ask is
`[ADDRESS] -> (QUALIFIER) -> [COST] -> BIT`, put with `host_put` and read with `host_read`
(`LStar/src/cu/transpiler/lstar/protocol/query/host_entry.h`), with nothing between them and the part. No outside tool is in the loop: no
compiler, assembler, disassembler, object reader, vendor runtime or driver library. A word that went through one is
that tool's answer and not the part's.

The SASS probe under `LStar/utils/test/src/cu/transpiler/lstar/interface/` and everything it calls
(`nvcc`, `nvdisasm`, `cuobjdump`, `interface_ptx_probe`, the vendor runtime) is scaffolding. It is an answer key in the
sense of `precepts.h`. A reader may use it to form a question, and to check a derivation after the run. It is never a
channel of a derivation, never the place where the work resumes, and never a source of protocol answers.

When the way to reach a part is unclear, the answer is the protocol at the addresses of the part. It is never a tool
that already knows.

Ask, and remember the answer. It does not get more complicated than that at any layer. The baseline is asks in
memory. A chain profile is asks in memory at each cut. The best path is a comparison of two sets of asks in memory.
There is no model and no prediction, and a known entry never goes away.

**Gate, then rank. Never one score.** A relation holds or it does not, and that answer carries no noise. A
cost is a measurement, and each cost carries noise. The two do different jobs, and nothing ever adds them together.
Precepts filter the candidates down to the admissible ones, and cost orders the survivors.

Put both in one number, and a cheap wrong arrangement outranks a correct slow one. Nothing in the result then
tells which type of agreement won. Kept apart, measurement noise can cost speed and can never cost correctness. The
gate removes each wrong arrangement before the rank starts.

The count of arrangements that survive the gate is itself a reading, and it stays. One survivor means the precepts decide
that operator. Many means they do not, and the answer to that is another relation, never more measurement.

**A precept is a question to put, never an answer to write.** Ask a target whether `1,1 -> 2` holds in its
definition, and the loop works. Read what the answer should be and write it into the `.krs`, and the loop lies to
itself. Both look like a use of the precepts.

`precepts.h` and `word_web.h` are answer keys. A reader may use them to
form a question, and to check a derivation after the run. Nothing that derives may read them to fill a form in.

A count of precepts satisfied is not a score either, and the reason is separate from the one above. Put five cases
to the candidate set of the ladder, and one of them decides it alone. The other four are surplus, and the rest then
imply each of the five. A count over a set like that weights one fact several times, at weights that nobody set.

Cut the set down to its subset that decides before you take any count off it.
`utils/maint/engine/order_check.py` does that mechanically. Run it each time you add a case.

**An answer holds only under the conditions of its ask.** A reading is an answer for the part and the size of
its ask, and for nothing else by default. A foundation that carried three stories is no foundation for a tower. It is
not a floor of some other structure either.

`order_check.py` prices both transplants. The best arrangement at one size costs 79 times the best at a larger one.
A winner spliced onto another part costs 3 times the own best of that part. Across both at once, the penalties
multiply. Some parts agree and some do not, and no reading from one part says which.

So each answer carries the part and the size beside it. A reader outside either has nothing, and has to ask. The
general block in `.kdm` is the fallback for a member with no measurement. It is never a result borrowed from a
member that has one.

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

**The transpiler never becomes a compiler.** It reads a program through one ruleset and writes it through another,
form for form, by the place of each form in the schema. It gets nothing that the back end of a compiler does. It has no
pattern read off source text, no type promotion, no fold by heuristic and no instruction chosen by hand. It has no
pass that rewrites what a form wrote.

What the transpiler does not know, it asks of the part through
the query protocol. The answer goes into the files, and never into the transpiler as a pass.

**Files separate concerns instead of data.** Each file holds one concern, and its stem names the concept or thing:
- `<target>.krs` is how to write the target.
- `<part>.krs` is the operations of the part: its base operations, its chains through the limbs of a register, and
  each operation of its own.
- `<part>.kdm` is the device map: the registers, widths, loads, stores and pipes of the part.
- `<target>.ksc` is what the system said: its classes and its folds.

No file defines an operation twice, and no form name defines an operation again for a width or a sign.

**An entry names its relation on its own line.** A reader reads a file as a dictionary of entries. No entry waits on
another, and no file needs a read before another. The place of a line in its file does not decide what it means.

**The search for absurdities goes in layers, and the layers are a web.** First read each file alone, and find its
absurdities there. Then read the relations between the files that a target reads together. Then read the whole set
against the schema. Then read the map from the set of one target to the set of another. Each layer builds on the one
before.

The first look at a set is an experiment: load the files in Python and check them against each other until the
absurdities show. What the experiments find then goes into the own logic of the reader (`ruleset_core_relation.h`).
It reads any combination of files, knows no target, and holds no container of the standard library. Its memory
belongs to the caller, sized from the files.

**A relation has a witness or is open.** A relation has a witness where each set with its entries holds it. It is
then a verdict on any part of a set that a reader reads. A relation of absence holds only of a whole set, and we
know of no whole set. Thus it is open, and never a verdict.

**The query protocol learns the absurdities.** The text witnesses that two names are one operation, and only the
part witnesses that they are two. The protocol puts to the part what the text leaves open, as it puts the forms of
a position, in the order of the descent. The first case apart closes a pair as two operations. A pair alike on each
case asked stays open with its count of cases (Q19, P10 in the query protocol table). Its questions and answers go
to `Lstar.klq`, and the operations of each language read off them to the `.klm` of that language.

A finding goes into the query protocol or into the files. It never goes into the engine's tooling under `utils/maint` or `utils/test`, which reads the engine and is
not where the engine learns.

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
     - `src/build_engine.sh` names 51 module folders that are not in the tree (`engine/compiler/cycle`,
       `engine/nbody/max_tree`, `engine/formats/zarr` and the rest). Its `.cu` glob passes over a missing folder
       without a word; its portable `.c` loop passes a pattern no file matches to the compiler.
       `examples/cell_tracking/build_engine.sh` carries the `c/...` folders that are, and stops at
       `engine_internal.h`'s `codegen_device.h`, whose folder its include path does not carry.
       `examples/cell_tracking/build_driver.sh` carries it.
   - Against the method or the engine's boundary.
     - The engine and the transpiler include each other. `engine_internal.h` and `cycle_shared.h` include
       `codegen_device.h`, `asm_printer.h`, `c_target.h` and `ptx_target.h`; `asm_printer_internal.h` includes the
       engine's cycle, keymath and key_schedule; `EngineModule` names QASM and INTERFACE. No module reaches another.
     - The engine names cells. `schedule.cu` writes `cell_tracking.program`, `spiral_table.h` holds the cell table's
       1182-step spiral.
     - Numbers written into the machine: the noise detector's bins and windows from one data set's transfer curve in
       `compression_table.md`; the Rice block, `k` width and escape; the tessera and qasm job times.
     - `tessera_core_wants` reserves the more of located plus declared and the retained peak, the rule the scheduler
       document says is not approved. `tessera_core_remember` retains the last run's peak and not the max: one light
       run lowers the next reservation.
     - Modules outside the engine's shape answer a bare -1 or an int with no `EngineError`: `body_overlap`,
       `heaviest_matching`, `shift_agreement`, `golden_bands`, `residual_survey`, `climb_machine`, `schedule` and
       `radix_keys`. orior and render retain their own house style. `container_write`, `container_layout` and
       `sass_assemble` give their reasons by `printf`.
     - Six files pass 500 lines: `sass_assemble.c` 1002, `sass_machine.c` 550, `cycle_compile.cu` 524,
       `code_generator.cu` 523, `cycle_record_launch.cu` 511 and `cycle.c` 508.
   - Documents the tree contradicts.
     - CRC-64 guards `EngineProgramBlock`, the `.oapx` and the `.bapx`; the seal guards the `.kcr`.
       `compression_tower.md`'s byte table for 44b6_0113de3b positions a CRC-64 word in the `.kcr`, and the table is
       mended by measuring that file again.
     - `file_types_table.md` has no `.kdm` or `.ksc` and holds `.ksh` and `.ans`, where this plan's six are `.kcr`,
       `.krs`, `.kcs`, `.knf`, `.kdm` and `.ksc`.

2. **`.krs` has no derived half.** Five exist, all by hand. No ask can complete one. A partly written one is the
   normal case and not a failure.

3. **The answer keys still hold the weight.** `precepts.h` holds 19 precepts and `word_web.h` 19 words, both typed.
   `sm_86.khw` is one run's output read back as an input. These are for checking a derivation against. Nothing
   that derives may read them.

4. **Not every relation has an ask.** An atomic add has no relation put for it. `global_add_atomic_word` waits on
   that, and not on a name a disassembler will not print.

5. **VHDL is a target on the Pi**, built on the `cell_tracking` branch at `bbc464b`, off main. State forms cut the
   program into clock states and `vhdl.krs` writes a clocked entity. In progress, uncommitted, and the device
   writes where the host refuses.

6. **Not proved.** Of the 56 suites of the matrix, 42 hold each check on the current tree:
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
   (`verto/src/cu/transpiler/vendor_bin_layouts/nvidia/cubin_safe.h`, `verto/src/cu/transpiler/vendor_bin_layouts/nvidia/cubin_safe/`) holds each instruction that a kernel reaches:
   - to the safe scheduler word;
   - to no branch and no wait;
   - to one instruction at max that no form holds;
   - to an EXIT that each thread takes.

   Both `orior_cubin_run` and `interface_sass_probe` refuse a cubin that breaks a rule before the driver sees it.
   `verto/src/cu/transpiler/vendor_bin_layouts/nvidia/scaffolding/cubin_safe_check.sh` holds the gate to one case a rule,
   15 checks, 0 failed. `learn turns` puts each turned bit of a form to the part through the gate. It skips a bit
   whose key holds a branch or a wait before it reaches the part. A loop ask branches by its nature. The suite keeps
   it from the part until a rule says when a loop ends.

7. **One function of 132 runs on the device.** `deps/base/includes/base/exact_types/integerfloats/double_fields/double_fields.cu` holds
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
