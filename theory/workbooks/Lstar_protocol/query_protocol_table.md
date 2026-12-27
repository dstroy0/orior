# The query protocol table

**Purpose:** The query protocol step by step. For each step: what it asks, the algebra it holds to, what it does and what it wants. Also what we tried, what that gave, its status, and the next move.
**Scope:** each step between a question put to a target and a branch that consumes the answer. That is the ask, the unbound and bound passes, the gate, the order of asks, the contention read, cross-branch comparison and the record.

Its inputs are the entries of `Lstar.klq`, the bridge between languages, and of each language's `.klm`. Each step gives back entries of them. The protocol's form and its mnemonics are in [gnascor.md](../../../src/cu/transpiler/gnascor.md). Its open work is in this table. That is each step's next move, then the protocol and its open work, then the run as a database. Statuses follow [README.md](../engine/README.md), and each status names the run behind it.

## The rule the protocol must satisfy

**Gate, then rank. Never one score.** A relation holds or it does not, and that answer carries no noise. A cost is a measurement, and each cost carries noise. The gate decides which candidates are admissible, and the rank orders the survivors; nothing ever adds the two together. Kept apart, a noisy cost can cost speed, and can never cost correctness.

The engine already holds this rule in its own descent (`includes/compute/instrument/orior/orior_descent.h`). Survival is a conjunction, and order cannot change a conjunction. A planner that steers badly costs speed, and never a wrong survivor.

**Steer on what we know to be true.** Each relation of the ladder is arithmetic that each system that computes agrees about, and the host computes it. The host plans the gate against that ground truth.

A target gets only the cases that the plan placed.

## The inputs

**The inputs are entries.** The form names of the schema are the keys of `Lstar.klq`. They belong to gnascor, and to no target. For each key it holds:
   - the pairs of forms whose sameness the text leaves open;
   - the cases put to them;
   - the verdict: closed as two operations with the witness case, or open with its count of cases alike.

A language's `.klm`, as `cu.klm` or `sass.klm`, keys that language's names to the bridge. Each entry names its relation on its own line. An address is a key of the bridge, read through a language's map. A map from one language to another goes through the bridge: `cu.klm` to `Lstar.klq` to `sass.klm`.

`orior_klq_write` (`src/cu/transpiler/lstar/protocol`, run by `imp protocol write bridge`) writes `Lstar.klq` and each given language's `.klm` beside the rulesets. The forms of each line are in `includes/file_defs/klq` and `klm`. No step reads one.

**A reading of a part of a set is 1, 0 or gray.** We know of no whole set of entries.
- A relation with a witness that holds of a part holds of each set with that part. Its 1 is a verdict.
- Where it does not hold, an added file can make it hold, and the reading is gray.
- A relation of absence reads the other way. Each set with a given name gives it, and that 0 is a verdict.
- A name not given is gray.

The state gray is gnascor's: no answer. It is not void, which is an answer of no (P1, P10).

## The files

Each file of the protocol, by what it holds. Paths are from the root of the tree.

**The ask and the bus.** `src/cu/transpiler/lstar/protocol/query/`

| file | holds |
|---|---|
| `host_entry.h` | the two relations a host is reached by, a word put and a word read at an address, and the type an address shows and the width a sizing register names |
| `query_put.h`, `query_put.c` | one ask: an address, a qualifier, the cost read off a clock found by asking, and the bit with its type (Q1, P1) |
| `query_interface.h`, `query_interface.c` | asks put from inside the interface in probes it can lose, an ending retained as the answer of the address that caused it (Q1) |
| `query_walk.c` | the program a walk of asks runs as, inside the cell |
| `classify_walk.c` | the program a classify walk runs as: the type ask at each address of a span |
| `bus_enum.h`, `bus_enum.c` | the enumeration region found in a run of types: a fixed identifier beside a live sizing register at one stride |
| `bus_enum_walk.h`, `bus_enum_walk.c` | the classify walk driven over a span in probes, and the region read from it |
| `answer_read.h`, `answer_read.c` | what the part answered of an ask, alike, apart, refused or nothing against the host's bracket at the result's width, and gray where no answer decides it (P11) |

**The channel.** `src/cu/transpiler/lstar/protocol/teacher/`

| file | holds |
|---|---|
| `run_channel.h`, `run_channel/run_channel.c` | the run channel: a container in, eight words put, four read back, and an outcome of answered, nothing, illegal, withheld or no channel (Q1, Q15). The source has the carrier's words, a dry channel and an answer read; a question carried alone or a round carried in processes; the pop and the cross over a round, and the round listed again; the check before the part, the conferences a hold calls and a register count raised; the panic on the line, the conference a refusal calls and the stop; R read and retained |

**The overseer.** `src/cu/transpiler/lstar/protocol/overseer/`

| file | holds |
|---|---|
| `overseer.h`, `overseer.c` | the conference a refusal or a hold calls: every party's account, the ruling by consensus, the lesson retained and the admission past the gate's rule 3 |

**The gate.** `src/cu/transpiler/lstar/protocol/gate/`

| file | holds |
|---|---|
| `chain_build.h`, `chain_build.c` | every arrangement of primitives that answers a relation's cases (Q4) |
| `survivors.h`, `survivors.c` | the candidates that fail no case, the descent's order with the max-failed case first, and the price of an order (P2, Q4, Q11) |

**The ladder.** `src/cu/transpiler/lstar/protocol/counterexample/`

| file | holds |
|---|---|
| `ladder.h` | the relations known before anything is met, written as cases |

**The order and the rank.** `src/cu/transpiler/lstar/protocol/order/`

| file | holds |
|---|---|
| `hadamard_order.h`, `hadamard_order.c` | the known order of asks, its solve, and the read of whether the links contend (Q5, Q7, P3, P4) |
| `query_order.h`, `query_order.c` | the known order put through the protocol, each cost an exact rational (Q5) |
| `stem_group.h`, `stem_group.c` | members grouped on anchors by a rule the members alone fix (Q13) |
| `scheduler.h`, `scheduler.c` | the gray entries of every set as a queue, the ask that settles the max put first, carried in rounds through the channel (P13) |

**The record.** `includes/file_defs/kqr/`

| file | holds |
|---|---|
| `kqr.h`, `kqr_record.h`, `kqr_record/` | R: every ask with its answer, the part and the size it was read on, read whole when opened and written whole when closed, an ask it holds not put again (Q9, Q10, P13) |

**The interface.** `src/cu/transpiler/lstar/interface/`

| file | holds |
|---|---|
| `interface.h`, `lstar_interface.c` | the probe runner: a probe asks the target one question in a process the interface can lose, and its ending is read, exited, signaled, faulted or out of time, the fault named the same on every host |
| `interface_names.c` | the name of each ending and each fault |

**The machine files, written.** `src/cu/transpiler/lstar/protocol/khw_learn/` learns; `includes/file_defs/` writes.

| file | holds |
|---|---|
| `khw_learn/`, `khw/khw_write/` | a part's forms learned by asking the part and its `.khw` written from the answers: the position found, the relation asked, the fields turned and the runs set to the two registers, in the passes discover, turns and registers, the composed passes stale, late, branch and reach, the costs, the frame round, the seeds and the turning case (P8, P9, Q16, Q17) |
| `krs/krs_write.c`, `krs/krs_write/` | the part's ruleset written from the forms the part answered for, each word's forms ranked by P6 off the costs the `.ksc` keeps, the head, the fixed lines and the frame forms from the `.ksc` rows (Step 11) |
| `ksc/ksc.c`, `gsm/gsm_write.c` | the part's `.ksc` and the `.gsm` written from the verdicts |
| `kdm/kdm_write.c` | a part's `.kdm`, the arrangements of primitives that produce each operator, found from the relations alone, costs carried forward across a rewrite (Q2) |

**The part.** `src/cu/transpiler/vendor_bin_layouts/nvidia/`

| file | holds |
|---|---|
| `monolith.cu`, `monolith.h` | one program holding every base precept between tags, its costed chains and their layout (Q2, Q17) |

**The relations of the text.** `includes/text/parsers/`

| file | holds |
|---|---|
| `ruleset_core_relation.h` | the absurd relations among the entries of any files read together, and the map from one set to another (Q19, P10) |
| `ruleset_flat.h`, `ruleset_flat/` | the files a ruleset is read from, read into the caller's memory, and what each relation says |

**The bridge.** `src/cu/transpiler/lstar/protocol/table/`

| file | holds |
|---|---|
| `klq_write.cu` | the bridge written: `Lstar.klq` and each language's `.klm`, run by `imp protocol write bridge` |
| `klq_identity.cu` | a candidate chain sifted through the identities of nvcc's writing of the stick before any of it is put to the part (Q19) |
| `klq_decoder.cu` | a pair's verdict read back to its set and its concept, written beneath the pair |
| `carrier_flow.h` | a carrier's links read as what each writes, reads and loads, each register followed back to the operands of a case (P13) |
| `concept_product.h` | a pair's product, what its two forms make of what they read, accumulated put by put and named a concept once it is whole (P13) |

Git tracks the rulesets `c.krs`, `cu.krs`, `pcie.krs`, `vhdl.krs` and `yosys.krs` here, and of the `.klm`, `cu.klm` and `openqasm2_0.klm`. The bridge writes `Lstar.klq`, `sass.klm` and `sass.krs` as it learns the SASS forms. `imp protocol pairs pair` writes each pair's verdict beneath it.

**The query.** It has three parts:
- the query, in C at `ui/query/src` (the section "The query" below);
- `ui/cli/src/runs/query_jobs.c`, its face on the command line;
- an item of the Protocol menu in `ui/cli/commands.json`, the one list that the command line and the window both read.

`imp protocol query --<from> --<to> [--<part>]` names three things. They are the language of the program, the target language, and the part where it runs. The bridge's folder must hold each whole: a language as its `.klm` and `.krs`, and a part as its `.khw`, `.kqr` and `.ksc`.

It is one job of the catalog. First it writes the bridge over the two rulesets (`write bridge`). Then, where it names a part, it puts the bridge's pairs to the part (`pairs pair --part <part> --to <language>`). For a name that the folder does not hold whole, the answer lists each absent file, and nothing runs.

**The checks.** `utils/test/src/cu/transpiler/lstar/protocol/`, built and run by `utils/maint/engine/chain_check.sh`

| file | holds |
|---|---|
| `query_put_check.c` | the ask checked against addresses whose answers are known (Q1) |
| `query_interface_check.c` | walks of asks from inside the interface checked against known addresses (Q1) |
| `host_entry_check.c` | the type and the width read from words put and given back |
| `bus_enum_check.c` | the classify and width asks, the region found, and the walk in probes |
| `gate_descent.c` | the gate run as the engine's own descent (Q4, Q15) |
| `chain_check.c` | how much of a relation the ladder's own cases decide (Q4) |
| `hadamard_order_check.c` | the known order checked against its exact claims at every size (Q5, Q7) |
| `query_order_check.c`, `query_descent.h` | the known order put to the host, its run size and passes steered by the part (Q5) |
| `branch_side_check.c` | whether the side a branch is asked from leaves a mark (gnascor Open 4) |
| `stem_group_check.c` | the stem rule checked against what it says (Q13) |
| `survivors_check.c` | the survivors a conjunction, no order of the cases changing which are, and the descent's price (P2, Q4) |
| `answer_read_check.c` | the four answers read against the host's bracket, and gray where no answer decides (P11) |
| `scheduler_check.c` | the queue of gray entries, the max-settling ask first, carried in rounds; the stop once a panic is ruled on, at a round's end, and the round going on past a clean refusal (P13, the airlock) |
| `overseer_check.c`, `overseer_carrier.c` | the conference checked against its consensus and its lessons, on a carrier of the check's own |
| `frame_check.c` | the halving walk, the frame's rows written and read back, the head and the fixed lines of the ruleset (Open 6.2, 6.3) |
| `../parser/frame_relation_check.c`, `../parser/turning_check.c` | the frame relations' host answers; a ladder form's turning case and whether its runs are whole (Open 6.4) |
| `../../vendor_bin_layouts/nvidia/naming_check.c`, `../../vendor_bin_layouts/nvidia/cubin_listing_check.c` | the vendor's writer's texts on forms written by hand (Open 6.4); a cubin's listing cut into each kernel's as the vendor prints it read alone |
| `../parser/relation_check.c`, `../parser/halted_round_check.c` | the register fields asked whole, the stored forms asked again and the lines they leave; a stage that reaches no part leaves its form as it was (Open 6.4) |
| `../parser/round_related_check.c`, `../../vendor_bin_layouts/nvidia/assemble_check.c` | what a round answers, read back to each form of it, and the register that a form writes; a text assembled through the machine file and read back (Open 6.4) |
| `../../vendor_bin_layouts/nvidia/address_check.c` | the address flow of a probe, through general and uniform registers and the descriptor; a load or store at the probe against its registers, its bound and its alignment |
| `../../vendor_bin_layouts/nvidia/constant_check.c`, `../../vendor_bin_layouts/nvidia/gate_lists_check.c` | the greatest legal stall of a class, the probe's barriers and the constant read's bank and alignment; the gated and admitted lists sorted and searched |
| `../../vendor_bin_layouts/nvidia/seeds_check.c` | a memory class's address and offset runs learned from the stick's text against its encodings |
| `record_identity_check.c` | the identity of a question in R, one byte more where the probe is a late operation |
| `../../../types/file_defs/qry/qry_named_check.c`, `../../../types/file_defs/qry/qry_settled_check.c` | the latest record of each name of a round in one walk of the run; the writer's pause after an append |

**The record, checked.** `utils/test/src/cu/types/file_defs/kqr/kqr_check.c`, built and run by `chain_check.sh`: R read whole and written whole, an ask it holds not put again (Q9).

**The relations, checked.** `utils/test/src/cu/transpiler/rmc/ruleset_read_test.cu`, run by `ruleset_read_test.sh`: every target's files and the map between cu's and sass's (Q19).

**The part, asked.** `src/cu/transpiler/vendor_bin_layouts/nvidia/scaffolding/`: the SASS probe (`interface_sass_probe_*.c`, `interface_sass_probe.h`), its runs (`interface_sass_*.sh`) and their records (`interface_sass_*.md`) (Q16, Q17). The probe goes through the toolkit and is scaffolding, an answer key and never the run channel.

**The readings.** `utils/maint/engine/`: `measure_check.py` (Q5, Q6, Q7), `order_check.py` (Q10 to Q14), `gnascor_read.py`, `gnascor_trace.c`, `gnascor_scenario.txt` and `gnascor_measure.py` (the state machine read off asks).

## The table

| step | the algebra it holds to | does | wants | tried, and what it gave | status | next |
|---|---|---|---|---|---|---|
| **Q1. The ask** | `[address] -> (qualifier) -> [cost] -> bit`. The qualifier asks for a state validation and never a data payload. Over the bridge the address is a key of `Lstar.klq` read through a language's `.klm`, `[key] -> (relation) -> [cost] -> bit`, and the qualifier asks one relation of the entries the key names. A relation of the text carries no cost, and its bit is 1, 0 or gray (P1). | `src/cu/transpiler/lstar/protocol/teacher/run_channel.h` declares the channel and `run_channel/` implements it: a container in, eight words put, four read back, and an outcome of answered, nothing, illegal, withheld or no channel; `run_channel_put` and `run_channel_put_many` are what the teacher (`orior_khw_learn`) and the identity (`orior_klq_identity`) put every question through, each round through the airlock first. The channel carries a question through the vendor's driver, and the carrier reads the clock this row names around each launch it times where the part has named one (the timer register, found by asking): the launch's cost is the word's advance in the clock's own count, and the answer says so, `clock address <offset>`. Where the part names none or the BAR0 driver is not reached the launches are timed by two stamps of the part's own nanosecond clock, one kernel before the launch and one after it, in steps of 1024 ns. A launch whole is still a launch, and no form's cost is read off one (the ladder's words, the costs): a form's cost is above a launch only over the order's many links (Open 4). | Every ask put with `host_put` and read with `host_read` (`src/cu/transpiler/lstar/protocol/query/host_entry.h`) and nothing between them and the part: no compiler, assembler, disassembler, object reader, vendor runtime or driver library. Where a part's addresses lie is itself asked, an address holding, fixed, live or answering nothing. The SASS probe under `src/cu/transpiler/vendor_bin_layouts/nvidia/scaffolding/` runs through the toolkit and is scaffolding, an answer key and never this channel. An ask at a key carries the key and the language it is read through, and its answer is written to the key's entry in `Lstar.klq`. | **Proved** on the host (`utils/test/src/cu/transpiler/lstar/protocol/query_put_check.c`, run by `utils/maint/engine/chain_check.sh`, 16 checks, 0 failed): `query_put` (`src/cu/transpiler/lstar/protocol/query/query_put.{h,c}`) finds memory the test owns holding and leaves it as it was, reads a written word as that word and no other, reads a register nothing writes as not advancing, and reads a bound with no clock as past the bound. **Measured**: the host's interrupt time at a fixed address advances under the ask, in steps of half a millisecond to a millisecond, and an ask clocked on it reads a cost of a whole step or nothing. A bound from it judges a run of asks. **Proved** from inside the interface (`utils/test/src/cu/transpiler/lstar/protocol/query_interface_check.c`, 8 checks, 0 failed): `query_interface_walk` (`src/cu/transpiler/lstar/protocol/query/query_interface.{h,c}`) runs `query_walk` in a probe and retains an ending as the answer of the address that caused it. A read at address 0 ends the asker on an address fault, the page every Windows process shares answers 64 reads in one child and ends the asker on a put at each word, and of its first sixteen words the walk finds the two its layout names as counters, at 0x8 and 0x14. | **proved** (the ask on the host, the walk from the interface), **measured** (the host clock's step) | The run channel made of asks of this form (Open 1, after the algebra): the enumeration space found not by a written address but by its answer, a FIXED identifier beside a LIVE sizing register repeating at one stride, the type from `host_address_ask` and the stride from `period_read`; a region's width read from the mask a LIVE register gives back when written all ones, the part setting it. |
| **Q2. The unbound pass and the baseline** | An ask with no bound returns its cost in place of a bit. The spread of those costs is `.knf`, and every bound after is expressed against it. Over the bridge a cost is retained at the key it was read at, its spread beside it, and a cost read in one language is read at the same key in another. | `monolith_cost` (`src/cu/transpiler/vendor_bin_layouts/nvidia/monolith.cu`) reads the part's clock (`CS2R SR_CLOCKLO`) before and after a chain of each base precept, 100 steps a turn and `turns` turns, every step one PTX instruction under a predicate read from a parameter the assembler cannot see, and each precept again interleaved with every other. `monolith_run` puts it `cost runs` times and reads each section's least m, its spread s and its mean, and holds every chain's last word to `precept_applied` on the host. | A watchdog stop marked as a censored sample and not a cost. A reference ask put alongside each real one, in the same conditions. | **Measured** on the RTX 3070, sm_86 (`monolith_run`, 10000 turns of 100 steps, 16 runs, 315 checks, 0 failed): every single-instruction precept reads m = 4.05 to 4.06 cycles a step, NAND and NOR 8.05, NOP and MOV 0. The spread s reaches 2.22 cycles a step alone and 2.53 interleaved, and the means, 4.14 to 4.45, sit inside it. A chain written plainly comes out of the assembler as one instruction a turn, an empty fence after each step notwithstanding; predicated, every step is retained. | **measured** | The spread written to `.knf` as the part's floor, and the bound Q3 reads off it. |
| **Q3. The bound pass** | The same ask with a bound returns 1 or 0. A missing address, a false qualifier, a timeout, an error and too many cycles all read 0, and what separates them is retained in the baseline and not in the bit. Over the bridge the bound of an ask at a key is read off the spread retained at that key. | Nothing. | The bound read off Q2 and never written by hand. | Nothing has run. | **theory** | Follows Q2. |
| **Q4. The gate, as the engine's own descent** | Each candidate arrangement is an alignment, the relation's cases are the needle, and the oracle answers whether arrangement (`corpus_at - needle_at`) gives case `needle_at` the relation's word. `orior_steer_spawn_coarms` places the case that prunes max, stops where the best case prunes nothing, and leaves the survivors as its output. Over the bridge the candidates are the forms a language's `.klm` and the part's machine file give for a key, the cases are the key's in `Lstar.klq`, and the survivors are written back to the key. The reader's relations are a gate of the same form over a set of files: a set holding a witnessed absurd relation is refused, and no order of the files or of their lines changes which sets are refused (P2). | `utils/test/src/cu/transpiler/lstar/protocol/gate_descent.c`, built and run by `utils/maint/engine/chain_check.sh`, over every relation the ladder holds, against `chain_build`'s candidates and its own 512 sweep words. | The descent run on the host before any target is asked, and only the cases it placed put to the target. | **Proved**, every relation: the descent's survivors equal every candidate asked every case, and both equal what `chain_build` retains with its sweep on (add 1,202 of 1,227, take 1,047 of 1,083, up 411 of 698, down 408 of 559, same 0 of 8), 0 lost. A descent with the destroy rule off leaves the same count as one with it on. **Measured**, what decides each relation: one full-width sweep word decides add, take and same, and up and down need a second whose count reads zero (`0x43f96f40`, `0x3ef25a20`). No case the ladder holds is among them. Every impostor the ladder lets through, 507 in all, dies at the first or second case placed. **Measured**, the planning: a level reads every case against every survivor, 924,931 to 1,888,145 questions per relation. It runs on the host for that reason. **Measured** on the part (`descent.txt` of `imp protocol pairs writings`): the cases `gate_descent` places for each relation, one or two, are put to every arrangement it descends over, 3575 of them, on the part alone. What is on the part is on the host for every relation, and no verdict differs. | **proved** (survivors), **measured** (deciding cases, planning cost, the placed cases on the part) | Put the descent ahead of every ask in the loop, and read its survivor count as the reading it is (Q11). |
| **Q5. The order of asks for slicing** | A chain of `n` links measured by asks that each cover half the links, any two overlapping on a quarter: ask `r` covers link `c` where `(r + 1) & (c + 1)` has an odd count of ones, the rows of a Hadamard matrix of order `n + 1` with its first row and column dropped. One ask informs every link at once. The per-link solve is `(n + 1)·x = 4·Sᵀb - 2·(Σb)·1`, integer adds and a division by a power of two. Over the bridge a link is a key: a construct's lines, each read through a language's `.klm` to its key, and each link's solved cost is retained at that key. | `src/cu/transpiler/lstar/protocol/order/hadamard_order.{h,c}`: `hadamard_order_covers` gives the order from the link count alone and stores nothing, and `hadamard_order_solve` gives every link's cost scaled by `n + 1`. A count one short of a power of two, 3 to 63, has a known order, and every other count is refused and writes nothing. | A chain composed to a length a known order holds, and its asks emitted to a target (Q1). | **Proved** (`utils/test/src/cu/transpiler/lstar/protocol/hadamard_order_check.c`, run by `utils/maint/engine/chain_check.sh`, 1,231 checks, 0 failed, at 3, 7, 15, 31 and 63 links): `4·Sᵀ - 2·J` times `S` is `(n + 1)` times the identity entry by entry; every ask covers `(n + 1)/2` links and any two share `(n + 1)/4`; integer link costs solve back exactly at 1 to 8 passes; a fixed cost on every ask, and a cost growing with the square of the count an ask covers, each move every link by one amount and leave their order as it was; every count 0 to 127 without a known order is refused. **Measured**, against one ask per link at one budget (`python utils/maint/engine/measure_check.py`, check 4): the gain is (n + 1)/(2·√n), 1.09x at 3 links, 2.07x at 15, 8.16x at 255, against 1.15, 2.07 and 8.02 predicted. **Measured**, against a drawn order at the budget with nothing spare (check 5): the known order wins by 5.5x at the median worst-link error, 33.7x at the 95th and 125.1x at the worst of 400, and 17 of 400 drawn orders do not come apart at all. **Measured** on the host through the protocol (`utils/test/src/cu/transpiler/lstar/protocol/query_order_check.c`, run by `utils/maint/engine/chain_check.sh`): `query_order_put` (`src/cu/transpiler/lstar/protocol/order/query_order.{h,c}`) puts seven links, each a QUERY_ADVANCES ask at a register nothing writes and link k reading it 1 + 64·k times, on the clock the protocol finds by asking, read finely by counting reads of it between turns: each run's cost an exact rational, each of 64 passes solved on its own in exact integers, nothing rounded, summed or cut to a least. The run size is read off the part, the size whose weakest neighbor pair leans hardest; the floor against size has a least between the counting's spread and the interference long runs gather, and the size named moves from run to run (2^10 to 2^14 puts). Every neighbor pair reads dearer in 44 to 54 of 64 passes, past twice the spread. One read against five, QUERY_EQUALS against QUERY_HOLDS, does not order: an ask's own overhead is larger than four reads. | **proved** (the order, the solve and what the count's square does to it), **measured** (gain, known against drawn; the order put to the host) | Emit the order to the device once the run channel reaches its addresses. |
| **Q6. Slicing by adjacent cuts** | A chain's per-link cost read as the difference between neighboring prefix cuts. | Nothing uses it. | Nothing: it is retained as the number that failed it. | **Refuted** (`measure_check.py`, checks 1 and 2): a recovered link carries 1.43 floors of noise against a signal of 1.00 and orders 56% of link pairs correctly, where a coin orders 50%. 1,600 repeats of every cut order 95%. | **refuted** | Never tried again blind. Q5 replaces it. |
| **Q7. The contention read** | Where links contend the cost of a set is not the sum of its parts. Contention grows as the square of how many links an ask covers. What is left of a sweep ask's cost once the known order's links are taken out is read against a constant, the count and the square of the count, and contention is read where the square's slope clears twice its own spread: `Puy²·(N + 1) > 4·Pyy·Puu` with the count taken out, every term an exact integer. Over the bridge the links that contend are named by their keys, and a contention read is retained with the keys of the asks it was read over. | `hadamard_links_read` in `src/cu/transpiler/lstar/protocol/order/hadamard_order.c`. The sweep asks cover one link, half plus one and every link, in turn, each a prefix of an order of the links drawn from a seed. | Sweep asks emitted beside the known order's (Q1). | **Measured** (`hadamard_order_check.c`, 15 links, 4 passes of the known order, 45 sweep asks, 300 trials, costs in integers around an overhead with a spread of 1000 a pass): contention found on 3.0% with none, 83.6% with up to 80 a pair, 100% with up to 200. **Measured**, the two terms beside the square: every ask pays an overhead, and the known order spreads it evenly over every link, which reaches a sweep ask in proportion to the count it covers. Read against the square alone the read found contention on 0% at every amount; with the constant and the count taken out it reads as above. **Measured**, where the sweep asks sit: covering every count from 1 to 15 found 54.0% at up to 80 a pair, and the two ends and the middle found 83.6% from the same 45 asks, the false alarms 2.0% and 3.0%. **Measured** in floating point (`measure_check.py`, check 6): an additive solve's per-link answers are 1.27x as far off at 0.08 a pair, and the square's term carried in the solve brings them back to 1.01x. On the host the sweep asks are put and timed as exact rationals (`query_order_sweep`), and the read itself takes integer costs: it is not yet put over exact rationals, and no host reading of it is. **Measured** on the part (`monolith_run`, Q2): two chains with no link between them, interleaved a step at a time, cost the dearer of the two alone, in all 91 pairs of precepts that each cost a cycle a step or more. Chains that share no link do not contend. | **measured** | Emit the sweep asks to the device beside Q5's. |
| **Q8. Cross-branch comparison** | Two branches over one relation compared link by link through the signed per-link difference. The totals are even under swapping the branches and the question of which branch holds a link is odd under it. A total cannot answer it. The sign at each link is lead or rite, a difference inside the floor is dual, a link neither branch passes the gate on is void, and pass marks where the sign changes along the chain. Over the bridge two branches written in two languages are compared at the keys they share, each read through its own `.klm`, and a key one branch reaches and the other does not is gray at that link. | Nothing. | A crossing at a pass costed as its own link, because a path that switches branches pays for the switch. | Nothing has run. The rule that a symmetric magnitude cannot see an odd question is displayed on the first move in chess (`examples/game_theory/6_oracle/first_move_advantage.py`). | **theory** | Follows Q5. |
| **Q9. The record** | A known order is a carrier and a shuffle is not: the same asks reach the part either way, and only the record of the order makes the answers decodable. The record holds every ask, its order and its seed, every answer with its cost, refusals and censored samples each marked, and then the winning path per problem over those same asks. | `chain_shuffle` takes a seed. Every mode of `imp protocol pairs` writes the part's query record, `sm_86.kqr` (`includes/file_defs/kqr`, `kqr_record/`), beside R: every untimed ask and what came back, each case's word or the refusal, timed_out where the watchdog ended it and censored where the gate withheld it from the part to protect the whole, or the carrier would not write its container or give each case a thread; every timed ask a sample of its own with the nanoseconds its launches took; then each pair and its verdict. A cycle reads it first and asks the part only what no cycle asked, a timed ask excepted and an ask that timed out asked again until an answer resolves it. An ask the part answered illegal, timed or not, is censored every time after without a process, the part's answer retained as it gave it. The asks and samples are in the order they were put, each cycle that put a new one before them as `cycle <number> <mode>`, with `seed <seed>` where its mode draws one and `round <number>` in the pair mode; a cycle the record answers whole writes no line. | The query record, `.kqr`, under the member's stem beside `.kdm` and `.knf`, holding the order, the seed and the costs beside the asks (Open 3, after the algebra). The record stores what the host cannot reproduce and nothing it can. The known order follows from `n`, the sweep from its seed, the candidates from the ladder's cases and the descent's placement from those. The record holds those few numbers and the target's answers, and the file is small for that reason. `Lstar.klq` holds the questions put across languages and their verdicts; the record holds one member's asks and their costs. | **Measured** (`pairs pair`, seed 1): the first cycle puts 384 asks and writes them to `sm_86.kqr`; the second answers all 384 from it, starts no process, and writes the same bridge and the same record. The curve of task 1006 (`pairs curve 1006`) writes 293 samples, 278 with the nanoseconds its launches took and 15 refused. The six loads the stall walk read too soon after `IMAD.WIDE.U32` wrote their address are answered illegal, and are censored in every cycle after. | **measured** (the asks, the costs, the order and the seed) | Follows Q1. |
| **Q10. What an answer holds for** | A reading answers for the part it was taken on and the size it was taken at, and for nothing else by default. Over the bridge the part and the size are carried in the key's entry beside each answer, and a verdict of the text, which no part gave, carries neither. | Nothing records either. | The part and the size carried beside every answer. A generic block is the fallback for a member with nothing measured, never a result borrowed from one that has. | **Measured**, on modeled costs (`python utils/maint/engine/order_check.py`, check 11): the arrangement winning at size 3 costs 79.4x the best at size 300, a winner carried to another part costs 3.06x that part's best, and the two penalties multiply. | **measured** | Carry both in Q9's record. |
| **Q11. The survivor count** | How many candidates survive the gate is itself a reading. One survivor decides the operator, and many say the cases do not, which another relation answers and no measurement can. Over the bridge the count is retained at the key, and an open pair's count of cases alike is the same reading (P10). | Q4 reports it per relation. | Read in the loop and retained. | **Measured** (`order_check.py`, check 8): 32 candidates over add fall to 11, 5 and 1 as cases are put. Q4 gives the same reading on the ladder's real candidates. | **measured** | Read it where Q4 runs. |
| **Q12. One combined score** | Precepts satisfied and cost folded into one number at some exchange rate. | Nothing uses it. | Nothing: it is retained with the numbers that failed it. | **Not so** (`order_check.py`, checks 7 and 9): one score ships a wrong program at 2 of 5 exchange rates. A count of precepts satisfied is not a count of independent facts either: 1 of 5 cases decides add on its own, and every case is then implied by the rest. | **not so** | Never one score. The rule at the top of this table holds it. |
| **Q13. Membership by agreement inside a floor** | Two members share a stem where their readings agree inside a floor. | Nothing uses it. | Nothing: it is retained with the reason it fails. | **Not so** (`order_check.py`, check 10): asked from one member's floor, agreement is not symmetric, and taken at the coarser floor it is not transitive. sm_86 agrees with sm_87 and sm_87 with sm_89, and sm_86 does not agree with sm_89. | **not so** | A representative per group, or a rule that builds the group and names its anchor (Open 5, after the algebra). |
| **Q14. The readout** | The bits a branch consumes resolve to a four-character mnemonic per transition. Over the bridge a verdict reads 1 or 0 and an open reading reads gray, no answer, and a branch over keys reads gray where the bridge holds no verdict. | `gnascor.md` holds the two transition tables. | Each name covering more than one transition says where its distinctions are retained, as the bound pass retains them in the baseline. | **Measured** (`order_check.py`, check 12, read from `gnascor.md`): of 49 transitions in the state table, 12 resolve to a name nothing else uses, and sync covers 22. | **measured** | sync split, or its distinctions retained in the baseline (gnascor Open 4). |
| **Q15. One ask, many answers** | An ask can carry many checks and its answer one bit for each. The channel answers in `RUN_OUT_WORDS` words of 32 bits, 128 bits an ask. A single bit over a set, 1 where every check in it holds and the set halved on a 0, carries less: it pays only where checks seldom fail, and past a failing share of (3 - √5)/2, about 38%, asking one at a time costs fewer asks. Over the bridge a check is a pair of a key and one case, and a pair a case has closed as two operations is closed on every set of cases holding that case and is not asked again (P5). | Nothing emits a pooled ask. | A container that runs many checks in one launch and writes one bit each into its answer words. | **Measured** (`gate_descent.c`, every arrangement against the cases Q4 placed): add, 1,227 checks with 25 failing: 1,227 asks at one a check, 10 at one bit a check, 129 at one bit a set halved on a 0 and 299 with the checks in a drawn order; take, 1,083 checks with 36 failing: 1,083, 9, 145 and 367; up, 1,396 checks with 538 failing: 1,396, 11, 1,593 and 2,141; down, 1,118 checks with 263 failing: 1,118, 9, 927 and 1,389. One bit a check takes the fewest on every relation. One bit a set takes more than one a check on up, where 38.5% fail, and its count turns on how the failing checks sit together. | **measured** | The answer carries a bit a check, and Q1's container is built to write one. |
| **Q16. A form asked of the part** | A position of a ruleset is asked the way an operator is (P7). Every form the part's machine file holds is put in the position with its operands filled by their types, the cases of the position are put, and the forms that answer every case are timed and walked. The ruleset's form for the position is the part's answer. Over the bridge the position is a key of `Lstar.klq`, its candidates the machine file's forms, and the part's answer is written to the language's `.klm` at that key. | `loop_back_if` is asked so: `interface_sass_probe` given `loop` and a machine file (`src/cu/transpiler/vendor_bin_layouts/nvidia/scaffolding/interface_sass_probe_query/loops.c`), run alone against the cubins of an earlier run through `SASS_PATTERN` in `interface_sass_test.sh`. **Measured** on the RTX 3070, sm_86, in two runs: 2533 of the 2927 forms assemble, 1715 fall through and 8 come back on every count, every one a `BRA`. No form answers 2 without answering every count. `sass_loop_walk` agrees with all 8. The 8 cost 33.7 to 34.7 ns a turn, and the next costs 0.0525 ns a turn more than the least against a spread of 0.9260: no form costs less (P6), and `sass.krs` retains its `BRA`. **Measured** on the part (`imp protocol pairs writings`, `writings.txt` of its run): every form of the machine file that writes a register from registers, predicates and numbers alone, 745 of 2928, is put in place of the kernel's IADD3, each through the gate, and run over 256 cases at once: 5685 cubins, 5394 run and the part refuses 291. Every precept that carries a word holds under at least one form, and every ladder relation but same. Every arrangement of `sm_86.kdm`, written node by node from the writings found, answers its relation on every case (`chains.txt`): add 1202, take 1047, up 411 and down 408. Of `sass.krs`'s forms for the word web's eight words of one precept, six are writings the part gives, and `word_shl` and `word_shr` are not (`krs.txt`). | Every other position a `.krs` writes by hand asked the same way, each with its own relation's cases, on every part with a machine file. | The least cost read alone from one run: `BRA.CONV` in one run and `BRA` with a number in the next. Inside the spread the order is noise, and P6 reads it. | **proved** (the 8 forms, the walk), **measured** (their cost on sm_86, the writings and arrangements on the part) | Q17 says which positions to ask next. |
| **Q17. Checked against NVIDIA's compiler** | A program written as C source and as the part's own code answers the same on every lane and costs no more than what NVIDIA's compiler writes for the C (P8). Where it costs more, the forms NVIDIA's compiler wrote over that run are the next positions Q16 asks. Its listing is a reading of what the part can do and never a rule: a form enters a ruleset once the part answers for it. Over the bridge the program's lane is read `cu.klm` to `Lstar.klq` to `sass.klm`, and a relation the map holds is a line the lane cannot be read through as it is (P8). | The monolith (`src/cu/transpiler/vendor_bin_layouts/nvidia/monolith.cu`): one program holding every base precept between tags, built once by NVIDIA's compiler, its listing the answer key. `src/cu/transpiler/vendor_bin_layouts/nvidia/scaffolding/monolith_emit.sh` holds every block against our reader, our assembler and the word our compiler writes the block's precept with through `sass.krs`, and writes `monolith_differences.md` whole on every run. `src/cu/transpiler/vendor_bin_layouts/nvidia/scaffolding/sass_lane_needs.sh` decides the 8 record programs the host oracle runs for SASS: 16 lane programs written, 84 of the schema's 99 forms asked, every instruction assembled against sm_86's machine file (936 for arithmetic, 1110 for division, 0 refused), and no lane run on the part. The same programs run as C source on the record tests ([engine_table.md](../engine/engine_table.md), item 11). | Each lane assembled into a cubin and run where its C route runs; both read word for word against the host; both timed (P6) and their instructions counted; every program where ours costs more read form by form against NVIDIA's listing. | **Measured** (`monolith_differences.md`, 98 of NVIDIA's instructions over 18 blocks): where the machine file holds a form, our reader gives NVIDIA's text and our assembler its operation bits on every instruction. 1 has operation bits apart and 85 scheduler bits apart. **Measured**, each field the disassembler hides put to the disassembler a bit at a time: a field whose value renames the operation (`IMAD`'s multiplier at bits 32 to 63, `.MOV` at 0 and `.IADD` at 1), one whose 0 drops the operand (`BPT.TRAP`'s code from bit 34), the descriptor register a `term[URn]` address does not name, and an operand a form holds and does not print, whose run a sibling one bit away prints (`IMAD`'s carry-in at 87 to 90, in 685 forms). **Measured** on the part (`interface_sass_unprinted.md`: every value of each field written into a question's instruction and run over one case, no disassembler asked): `IMAD`'s carry-in without `.X` and `ISETP`'s predicate at 68 to 71 without `.EX` answer as printed at all 16 values. The 1 instruction still apart, `IMAD.IADD` with P2 at 87 to 90 where NVIDIA writes !PT, is apart only at bits the part does not read there. The load's bits 64 to 67 are one predicate, its index inverted at 64 to 66 with 000 for PT and bit 67 negating it, and a load whose predicate is false writes 0. Our assembler writes a printed load predicate there inverted, and the part answers P1, P2, !P1, !P2 and !PT as written. The descriptor register of the load (32 to 37) and of the store (64 to 69) is read whether bit 101 is set or clear: an odd register or UR62 is refused as an illegal instruction, and every even one below answers as printed whatever it holds. Bits 38 and 39 of the load and 70 and 71 of the store answer as printed at every value. **Measured** on the part over every form holding an unprinted operand (`interface_sass_unprinted_forms.md`, each form written with its operands filled by their types, four copies to a run): of 437 forms, 368 are asked, and 375 of their 379 runs answer alike at every value asked, every `ISETP`, `IMAD`, `LEA`, `HFMA2`, `F2FP`, `UIMAD` and `ULEA` among them. A kernel refuses a register number past the count it declares: `F2FP`'s run at 64 to 72 is refused at bits 68 to 71 under the 10 the pattern declares and answers alike at every bit under 255. None of the 40 atomics holding an unprinted register at 64 to 71 runs at its own bits: 22 are refused as illegal instructions, and 18 take a 32-bit or shared address nothing in the question backs. Every one was reached by turning bits; NVIDIA's compiler writes an atomic only for an atomic on `.global` through a 64-bit pointer, `ATOMG.E.ADD.64.STRONG.GPU` for `atom.global.add.u64`, `ATOMG.E.CAS.64.STRONG.GPU` for `atom.global.cas.b64` and `RED.E.ADD.STRONG.GPU` for `red.global.add.u32`. On its 64-bit add, run at every value of bits 64 to 71: 64 to 69 are the descriptor register, an odd one or UR62 refused and every other answering as printed whatever it holds; bit 70 clear is refused as an illegal address, and bit 71 set beside it as an illegal instruction. The pair R100 and R101 named there answers as printed at 0, at 4 and at 1 in its high word: no register is read from those bits. Asked of the part by `learn turns` and `learn registers` (`src/cu/transpiler/lstar/protocol/khw_learn/khw_learn.c`), each operation bit of every form turned and run, no disassembler asked, and the runs it reads kept in the machine file: a turned bit whose opcode holds a control transfer, a wait or no form is not run (P9). Our compiler writes AND, OR and XOR bit for bit, and JCC's guard and operation; SHL and SHR one bit apart, NVIDIA's `.W` against a clamp that answers 0 for a count of 32 or more where the precept wraps it; ADD and SUB as `IADD3` where NVIDIA writes `IMAD.IADD`; and for NOT, NAND, NOR, ASR, ROL, ROR and BRA it has no word. **Measured**, cost (P6): NVIDIA writes NAND and NOR as two `LOP3`, 8.05 cycles a step, where one `LOP3` is the gate, and ROL and ROR with the source's guard in front of the one `SHF` the part needs. | **measured** (the monolith and its record), **built** (the 16 lanes), **theory** (the lanes beside their C route) | Fix from the root up, each fix read off the record (Open 1, after the algebra): the machine file's missing forms, then `sass.krs`, then the word web. |
| **Q18. A register's width** | A register of the part holds w bits. A value of b bits past w is stored in as many registers as it takes to cover b, its words in an order the part sets, and a value of fewer bits is stored in the low bits of one. The width and the order are the part's own and differ from part to part, and the system classification routine asks both before any value is given a register. Over the bridge the width and the order are the part's `.kdm` entries, and a language's `.klm` keys a value to them and holds no width of its own. | Nothing asks them. The measuring stick's reader holds 32 bits to a register and a value of 64 bits in an even register and the one past it, its low word in the even register (`src/cu/transpiler/vendor_bin_layouts/nvidia/measuring_stick_engine.cpp`). | Each asked on the run channel and stored in the part's `.kdm`, by several questions that must agree: a register written 0xFF, 0xFFFF and 0xFFFFFFFF and one past each, read back for where the word is cut; 1 shifted left until it reads 0, the count of shifts the width; a sum carried past the top, read for where it comes back to 0; and a value of one bit, such as 0b1, put where a register is taken, which the part refuses and names the full width. | Nothing has run. | **theory** | Asked in the system classification routine on the run channel; the reader then takes the width and the order from the part's `.kdm`. |
| **Q19. Absurdity from a part of a set** | A relation among entries is witnessed where every set holding its entries holds it, and open where it is a relation of absence (P10). No set is known to be whole: a witnessed relation is a verdict on any part of a set holding its entries, and an open one never is. Sameness read off the part is a relation of absence over cases: one case apart witnesses two operations, and alike on every case asked leaves the two names open, as P2's survivors are. A map from one language to another is read through `Lstar.klq`, and of its relations a name one text with another on one side and two on the other, and a name given as another type, are witnessed, and a name the other language does not give is open. | `ruleset_core_relation.h` (`includes/text/parsers`) reads any files of rulesets, device maps and classifications together, each line an entry that names its relation on its own line, and retains 18 types of absurd relation with the entries each names. `RULESET_CORE_RELATION_OPEN` marks the two of absence: a construct's line writing a name no entry gives, and a schema name no entry gives. `ruleset_read_test.cu` fails a set on a witnessed relation and writes an open one. `klq_identity.cu` (`src/cu/transpiler/lstar/protocol`, run by `imp protocol pairs`) reads nvcc's writing of the measuring stick: two questions apart in one link a side are a slice whose two links are its identity, the carriers of an identity are gathered by their context in their own chains, each chain and each window of it is an identity at the first address it occurs at, and a candidate chain is sifted through those identities before any of it is put to the part. | Every word a language's parts make, put together by their categories with no part's meaning known, read through the language's `.klm` into the bridge's keys and checked against these relations first: a word that holds a witnessed one is thrown out and asked nothing. Each word left is asked one case at a time in the descent's order (Q4), of nvcc's writing of the measuring stick's question whose C the word is, with the host computing that C on the case, until the part is asked through the run channel (Q1). The first case apart closes a pair as two operations, and a pair alike on every case asked is retained with its count of cases (Q11). A test and the select that reads it are one word, a part's operands are parts of their own category, and a word no question compiles to stays gray. Each verdict is written to `Lstar.klq` at the pair's key, each case in the case form of `.gsm`, and each language's operations read off the verdicts to its `.klm`. A text the same as another's and a construct that is one form renamed are witnessed by the text and put to nothing. | **Measured** on the host (`ruleset_read_test.sh`, every target's files against its schema): sass 262 witnessed, ptx 65, c 25, cu 25, vhdl 9, yosys 0, and 0 open, every name a construct writes and every name a schema holds being given by a file its target reads. Files given on the command line are read the same way against no schema. **Measured**, the map read directly between two sets with no `.klm` written: cu's files to sass's hold 32 witnessed relations and 0 open, and sass's to cu's 32 and 0. **Measured** on the measuring stick (`imp protocol stick` and `imp protocol stick engine`, 1006 kernels, no device): of the 44 open pairs in sass's files, 15 are two forms writing the same operations apart in their operands, and 29 write different operations. nvcc writes both forms of each of the 29 in a question of the stick, and the engine both of 15. **Measured** on the stick's 1006 questions (`imp protocol pairs`, no device): 2972 slices carry 1007 identities in 1113 contexts. The host computes the 325 integer questions over 648 cases each, 351 contexts close on a case apart, 762 are asked of nothing, and rule 2 retains 4 links off the part. The 1006 chains hold 679 whole identities and 2029 primitives and read as 12492 constituents. nvcc's listing sifted through its own identities is known whole 1006 of 1006. Of the engine's 320 chains none is known whole: 63 of their links nvcc never writes, and 1832 of their pairs side by side nvcc never writes so. | **measured** (the relations on the host, the identities, contexts, chains and sift on the stick), **theory** (the questions put to the part) | Put the primitives together by their categories, sift each through the chain identities, and add those nvcc has never written to the stick as questions, each marked with the rule that retains it off the part where one does. |
| **Q20. The run, a database** | A run is a table for each area of it: the teacher's asks, the carrier's launches, the gate's verdicts, the overseer's conferences, the cross's pairs, the writers' files and the traces. A row is fixed numbers: its key, the run's sequence; its who, the source, the line, the program and the time; and the columns its table names. A text is stored once and a row names it by its number. A row names the rows it follows from by their keys, every relation one column cannot hold a row of the links table, and a question about a run is a walk over keys. A trace is rows: each carries the source and the line of the code that made it, and an area's trace is its rows in the order of their keys. A file is a view of the run, written in its place as the run ends. | A run's `.qry` is one table of blobs, a row a blob (`qry.h`). Each process of a run passes its ordinary blobs into a ring of its own and the writer moves each ring into the run in turn, a panic and a critical blob going in ahead of every member (`qry_member.h`). A file passed to the run is written in its place once the run ends (`qry_filed`), and while the run runs every file is read from memory: a file the run reads from the disk is taken into the run the first time it is read (`qry_file_read`). `.kqr` holds the teacher's asks as records of numbers and their texts once each (`krep_records.h`, Q9). A k-file a run is to write is a view of a table of the run: its head, each text and each record it holds a row, every record put, given other words or let go after a row, and the file written as its rows put it together (`krep_tabled_by`); the teacher's R and `orior_klq_identity`'s record are each a view of the table of asks (`kqr_tabled_by`). | A launch row and a pair row made on a run that reaches the part, and a tool outside the run pointed at a stream (The run, a database, after the algebra). | A ring for each member against the one lock (`build/harness/qry/hand_time.sh`, 1, 4 and 16 processes): a hand of 256 bytes a median of 0.1 µs against 1.2 to 1.4, its 99th hundredth 1.4 to 2.3 µs against 5.5 to 18; a hand of 64 KiB a median of 31 to 41 µs against 30 to 50 and its 99th hundredth 170 to 2491 µs against 56 to 341; every byte in the run as passed. The rows of a record put together the record as stored, every text and every record, on `kqr_check`'s own record before and after what a run puts and on the part's three records; the largest, 15023 records, is made a view in 77 ms and put together in 142 ms (`build/harness/kqr/table_time.sh`). | **measured** (the rings, the table of asks), **built** (files written as the run ends, every file read from memory while it runs, `.kqr` a view of the table of asks, the gate's verdicts, the carrier's launches, the overseer's accounts, conferences and lessons, the cross's pairs, the writers' files, the links and the table of texts, `orior_kdecode` the select over the tables) | A launch row and a pair row made on a run that reaches the part. |

## The algebra of the protocol

Every line is exact. A cost is a reading and carries a spread; a relation is arithmetic and carries none.

Each line takes the entries of the bridge as its inputs (The inputs, above).
- An address is a key σ of `Lstar.klq`.
- M_L is language L's `.klm`, which gives each name of L its key.
- K(σ) is the key's cases.
- A candidate is a form that a language's map, or the part's machine file, gives for σ.
- What a step finds goes back to σ.

### P1. The ask and its bound (Q1, Q2, Q3)

An ask a = (address, qualifier) returns, unbound, its cost t(a). Bound by β it returns one bit:

  bit(a) = [qualifier holds] · [t(a) ≤ β]

An address that is not there, a false qualifier, a timeout, an error and too many cycles all read 0. The baseline tells them apart: the spread of unbound costs. The bound comes off it (Q2), and nobody writes it by hand. A run that never returns is apart from all of these. It is a reset, and not a reading, and P9 holds it.

Over the bridge an ask is a = (σ, L, r). That is a key, the language of the map that it reads through, and a relation r of the entries that M_L gives at σ. A relation of the text carries no cost, and no bound enters it. On a part E of a set of entries:

  read(a, E) = 1 where r has a witness and r(E); 0 where r is a relation of absence and not r(E); gray otherwise

A relation that the part answers is forms f and g on the cases K(σ). It reads as P1 reads each answer, with its type. Thus a refusal from one where the other answers is a case apart:

  read(a, K) = 1 where f(k) ≠ g(k) for some k in K.
  It is gray where f(k) = g(k) for each k ∈ K, and |K| is its reading.

Neither ever reads 0: no answer of the part confirms two names one operation (P10).

### P2. The gate (Q4)

The gate checks a relation r on cases K = {k_1, …, k_m}. A candidate c survives when

  c(k) = r(k) for every k ∈ K

- **The survivors are a conjunction.** S = {c : c(k) = r(k) for each k ∈ K} does not depend on the order of K. No order of the cases changes which candidates survive.
- **The order is the price.** K in order π costs Σ_c f_π(c) evaluations. f_π(c) is the place of the first case that c fails, m for a survivor. The descent puts first the case that most of the candidates left fail.
- **No cost enters S.** A candidate that fails a case is wrong on each part, and no part gets an ask about it.
- **Proved** (Q4): the descent's survivors equal `chain_build`'s on each relation of the ladder.
- **Over the bridge.** C(σ) is the candidates of a key, and r_σ its relation. S(σ) = {c ∈ C(σ) : c(k) = r_σ(k) for each k ∈ K(σ)}, written back to σ.
- **The reader's gate over a set of files is the same conjunction.** It refuses a set E where R(E) for an absurd relation R with a witness. It then refuses it in each set that holds it. No order of the files, or of their lines, changes which sets it refuses: no entry waits on another. A set not refused is open, as a survivor of the gate is.

### P3. The order of asks (Q5)

Take a chain of n links, with n + 1 a power of two. Ask r covers link c where (r + 1) & (c + 1) has an odd count of ones. Those are the rows of a Hadamard matrix of order n + 1, with its first row and column dropped, read as 0 and 1. Let b_r be the cost that ask r returns, and x the per-link costs:

  (n + 1)·x = 4·Sᵀb − 2·(Σb)·1

- (n + 1)/2 asks cover each link, and any two links share (n + 1)/4. That is the identity 4·SᵀS − (n + 1)·J = (n + 1)·I, with Σb = ((n + 1)/2)·Σx. This page **proves** it for n = 3, 7, 15, 31 and 63.
- The solve is integer adds, and one division by a power of two (**proved**, Q5).
- Against one ask a link, the gain is (n + 1)/(2·√n), which approaches √(n + 1)/2 as n grows. Each x_c takes each b_r at a weight of ±2/(n + 1). Its squared spread is 4·n/(n + 1)² of one ask's.
- That is a derivation. **Measured**: 1.09, 2.07 and 8.16 at 3, 15 and 255 links, against 1.15, 2.07 and 8.02 (Q5).
- **Over the bridge.** The n links are keys σ_1, …, σ_n: a chain written in language L, with M_L to take each line to its key. x_c stays at σ_c. Two chains in two languages compare at the keys that they share (Q8).

### P4. Contention (Q7)

Each of N sweep asks covers a count u of links. Let y be the rest of its cost, once the known order's links come out. The model is y = α + γ·u + δ·u² + noise, and contention is δ > 0. With each sum centered and scaled by N,

  C_pq = N·Σpq − Σp·Σq

and the count taken out of the square s = u² and of the leftover y,

  P_ss = C_uu·C_ss − C_us²,  P_sy = C_uu·C_sy − C_us·C_uy,  P_yy = C_uu·C_yy − C_uy²

the square's slope P_sy/P_ss has a squared spread of (P_yy − P_sy²/P_ss)/((N − 3)·P_ss). That leaves N − 3 past the three unknowns. The slope is above twice its spread exactly when

  P_sy²·(N + 1) > 4·P_yy·P_ss

where each term is an exact integer, with no division (`hadamard_links_read`, `src/cu/transpiler/lstar/protocol/order/hadamard_order.c`). Fewer than three covered counts leave P_ss = 0, and nothing to read. P_sy ≤ 0 reads as an add.

Over the bridge, the u links that an ask covers are keys. A contention read stays with the keys of the asks that it read over.

### P5. One ask, many answers (Q15)

Take a set of checks, each of which fails with share p. The ask puts them as one bit: 1 where each check holds. A 0 halves the set.

Past p = (3 − √5)/2, about 0.382, one check at a time costs no more than any scheme that asks a set as one bit. (Cited from knowledge: P. Ungar, "The cutoff point for group testing", Comm. Pure Appl. Math. 13 (1960) 49–54.) The channel's answer of 128 bits carries one bit a check, and that pays on each relation (**measured**, Q15).

Over the bridge, a check is a pair (f, g) at a key and one case k, and its bit is [f(k) ≠ g(k)]. A pair that k closes stays closed on each K′ that holds k (P10), and gets no second ask. The checks still put at a key are its open pairs, each against the cases that it has not met yet.

### P6. The rank, read against its own spread (Q16, Q17)

Each survivor c runs T times, with runs t_c,1, …, t_c,T. Anything else that the host does makes a run longer, and never shorter:

  m_c = min_j t_c,j,  s_c = max_j t_c,j − m_c,  s = max_c s_c

With the survivors ordered by m, c_1 the least and c_2 the next, c_1 is the part's choice where

  m_c2 − m_c1 > s

Otherwise the survivors are one cost, and the ruleset keeps its form where a survivor writes that form. A form that no survivor writes is not one of the survivors, and P6 ranks the survivors only. Where it gave the word no form yet, or no survivor writes it, the survivors are one answer of the part's. The app then writes the one with the fewest operands, the first seen among those. The gate (P2) decides which candidates hold, and this rule orders the survivors. Nothing ever adds the two together.

Over the bridge the survivors are S(σ). The rank stays at σ, with the part and the size of its read (Q10). The language's `.klm` gives σ the form c_1 where m_c2 − m_c1 > s. Otherwise it keeps its form.

- **Measured** (Q16): 8 survivors in `loop_back_if`'s place on sm_86, m_c2 − m_c1 = 0.0525 ns a turn, against s = 0.9260. The least of one run, `BRA.CONV`, is not the least of the next, `BRA` with a number. A difference inside the spread gives that.
- **Measured** (Q2, the monolith): 15 precepts alone, a million steps a chain, 16 runs. The eleven single-instruction precepts sit within 0.006 cycles of each other in m, against s = 2.22: one cost. The two deltas that stand are 0 to 4.05, no instruction against one, and 4.06 to 8.05, one against two. `monolith_run` reads a delta inside s as dual or gray, and one past it as lead (gnascor).
- **Measured** (the costs pass, sm_86, query135): the 19 forms that the machine file names. Each got a time over 100 launches of the kernel, with the form at its position, on the driver's event timer.
  - The least launch of each form falls on a few ticks of 512 ns: 4095, 5119, 10239 and 17408.
  - The spread of 100 launches runs 58 to 267 µs. That is a whole launch, where a form costs a few cycles under it.
  - Two of the six take forms share the least, and each pair sits inside the spread. The rule gives `word_sub` no form.
  - The reading is the driver's clock, and not the ask's (Q1). Its rows in `sm_86.ksc` are in the driver's ticks. `orior_krs_write` separates no two forms off them.
  - A cost that P6 can rank a form by comes from the part's clock over many turns of the form. The monolith and `pairs cost` read `SR_CLOCKLO` around sixteen repeats, and separate single instructions at 4 cycles. The ask's own clock (Q1, Open 4) is the timer register.
  - The timer register and the stamps count nanoseconds, and the part's core clock moves between 375 MHz and 1770 MHz. Thus one form reads two costs from one run to the next. The costs pass counts core cycles instead, with a spread under 10 over 30720 (the ladder's words, the costs).

### P7. A form asked of the part (Q16)

The position is `loop_back_if loop where`. The question is a body the position closes:

  R7 ← 0, R0 ← N;  turn: R7 ← R7 + 1, R0 ← R0 − 1, P0 ← [R0 ≠ 0];  then the candidate, guarded by P0

- A candidate that takes the way back on P0 runs N turns and answers R7 = N.
- A candidate that falls through runs one turn and answers 1.
- N = 2 separates the two, 2 against 1.
- The counts after it, 1, 3, 5 and 64, hold the answer to N. A form that came back a fixed number of times answers that number, and not N.
- The candidates are each form in the part's machine file, changed as follows:
  - each register becomes R8, and each uniform one UR8, which the body does not keep;
  - a predicate becomes P0, with PT, RZ and URZ kept;
  - a label becomes the body's, and a number the distance back to it, 0x40 bytes over four instructions.
- Nothing decides beforehand which forms jump.
- `sass_loop_walk` walks a survivor. It reads its encoding back through the forms of the machine file. It checks it as a loop's way back: the flag, the distance, and each register that the body keeps as it was.
- **Proved** (Q16): 8 of the 2927 forms answer each count, each one a `BRA`, and the walk agrees with all 8. No form answers N = 2 without each count.
- **Over the bridge** the position is the key `loop_back_if`, and its cases are the counts. The 8 forms that answer each count are S(σ), kept at it.

### P8. Checked against NVIDIA's compiler (Q17)

For a program p, C(p) is its text through `c.krs`, and E(p) its lane through `sass.krs`. V(p) is what NVIDIA's compiler writes for C(p), and h(p) the host oracle's answer.

  E(p)(k) = V(p)(k) = h(p)(k) on every lane k

is the gate. The rank is P6 between E(p) and V(p), with |E(p)| and |V(p)|, their instruction counts, as a second reading. E(p) holds NVIDIA's line where m_E(p) − m_V(p) ≤ s.

- Where E(p) costs more, V(p)'s instructions over that part name forms, each in a position.
- Each position is a question for Q16. That is the forms of the machine file in that position, the cases of the position, and the survivors that P6 ranks.
- NVIDIA's listing names the question, and the part answers it.
- The loop closes when E(p) holds NVIDIA's line on each program p, and the part answered each form in each ruleset.
- **Over the bridge**, E(p) reads through `Lstar.klq`. M_cu takes each line of p, in cu's names, to its key. M_sass takes the key to sass's names. Thus E(p) = M_sass⁻¹ ∘ M_cu, applied to p.
  - A line whose key the map breaks, collapses or gives as another type does not read through as it is. Those are the map's relations with a witness (P10).
  - A key that sass gives no name for is open. E(p) is gray at that line, and not refused.
  - **Measured** (Q19): the map read directly between cu's set and sass's, with no `.klm` written. It has 32 relations with a witness each way, and 0 open.
- **Built:** E(p) for the 8 record programs that the host oracle runs: 16 lane programs, with each instruction assembled against sm_86's machine file (Q17).
- **Measured:** V(p) for the monolith's 18 blocks, one base precept each. The check holds it against our reader, our assembler and E(p), instruction by instruction (`monolith_differences.md`, Q17).
- **Theory:** the rest.

### P9. The part's own bound (Q1, Q16, Q17)

P1 counts a timeout among the readings of 0, and that holds only where the run returns. A run that never returns is a reading apart. The part's display watchdog ends it with a reset. Across a run of asks, that reset can hold a kernel's own watchdog past its bound. It then stops the host with a DPC_WATCHDOG_VIOLATION.

A body runs with no end only where control reaches a line that it passed, and the way back never closes. Four contexts reach it:

- A turned bit makes the instruction a branch to itself, or to a line before it. An isolated instruction turned this way is usually an illegal encoding. The part refuses it as a clean 0. The part does not refuse a turned branch.
- The body holds a read that it waits on: a register or a word read again until it carries a mark. The turned bit closes the wait. It hits the register that the read names, the value of the comparison, or the step that moves it.
  - loop_back_if (P7) is such a body, with its way back taken on P0 = [R0 ≠ 0].
  - A bit that stalls the step, or frees the branch, leaves it in a turn with no end.
- A barrier where each lane waits. A turned bit sends a lane down a path that never reaches it. The lanes that waited do not return.
- The scheduler word waits on a scoreboard barrier that a late result sets, and that result never clears it.
  - Above the operation, the encoding holds a stall, a write and a read barrier, and a wait over six barriers. The listing prints none of it.
  - A result ready after a fixed count carries that count as its stall.
  - A result that comes back late, a load or a memory read, sets a barrier instead. Whatever reads the register that it writes waits on that barrier.
  - A barrier that no instruction sets is at rest, and a wait on it resolves at once.
  - Take a barrier whose setter a turned bit sends a lane past. A wait on it never resolves, and the lane does not return.

The part refuses the local absurdity, an isolated instruction turned illegal, and the ask reads it. The read with a wait is where a turned bit writes a lawful instruction that breaks the wait. A lawful instruction runs where an illegal one refuses.

An ask that holds a read with a wait carries its own bound in the body. That is a turn count past which no turned bit runs. It keeps that count in registers out of reach of the turned bits. The form `loop_back_if` holds its candidate off the counter R0, with each register in the candidate made R8. The host's patience and the display watchdog are a reset, never the bound.

A check runs on an ask that turns an instruction's bits, before the ask goes out. The opcode, the low word's bits 0 to 11, names the operation. A turned instruction goes to the part only where its key holds forms in the machine file, with no control transfer or wait among them. Such an instruction falls through, whatever its other bits hold. A turn past the key leaves the operation as it was.

Each other turn gets a skipped mark, and runs on nothing. That closes the first context above for each key that the machine file holds (`src/cu/transpiler/vendor_bin_layouts/nvidia/cubin_safe/rules.c`, Q17).

The assembler sets the scheduler word once for a run, and no turned bit reaches it (`sass_control_safe`). It writes each instruction:
- to wait on all six barriers;
- to stall until each later reader of its result can read it, and the longest where the part did not answer that pair;
- to set a write barrier where the operation's result comes back late, and a read barrier where it is a store.

`cubin_safe` holds each instruction that it reads to that stall. The operation's schedule says which those are. It is a property of the operation, which the krs holds beside the scheduler's fields (`sass_operation_schedule`, `sass_machine`). It is not a property of the one encoding that the machine file first saw it with. That encoding sets no write barrier on `LDS`, and no read barrier on any store.

A turned bit lies at 0 to 104, and leaves 105 and up as they were. The safe word is on each flip, and no flip opens a path around a barrier's setter. This closes the scheduler context for a flip probe. There the body is straight-line, and the instruction that set each barrier clears it.

- **Measured** over the tree's CUDA sources, built by NVIDIA's compiler for sm_86 (`monolith_scheduler.md`). That is 72 cubins and 96976 instructions. Our reader named each, and read its bits 105 to 127 through the krs's fields, with no listing.
  - NVIDIA gives a write barrier at each place to `LDG`, `LDS.64`, `LDS.128`, `S2R`, `S2UR`, `F2I`, `I2F` and `ATOMG`.
  - It gives one at most places to `LDS`, `MUFU.RCP` and `F2I.FTZ`, and at none to 94 other operations.
  - A barrier counts its producers, and a wait on it holds until each of them is back. Of 1716 first reads of a late result with its own barrier, a wait on that barrier comes before all 1716. It sits at the reader, or at an instruction before it.
  - A late result with no barrier from NVIDIA sits behind another of the same operation, out of the same unit. 20 first reads, 16 of `LDS` and 4 of `MUFU.RCP`, sit behind a wait on a later one's barrier. The results come back in the order of their issue.
  - 6 of `MUFU.RCP` sit behind a wait on an earlier one's barrier, and at least 16 cycles past it.
  - No first read of a late result is behind no wait.
  - Each `STG`, `STL`, `ST`, `STS` and `RED` takes a read barrier at most places or each place.
  - The first read of a fixed result comes no sooner than 4 cycles on all 21 integer operations, timed over 67443 reads. It is 5 on `IMAD.U32`, `IMAD.WIDE` and `IMAD.WIDE.U32.X`, and 6 on `CS2R`.
  - The safe word waits on all six barriers at each instruction, and that holds each of these.
  - The published reverse engineering of the scheduler word agrees. Each part from SM75 on has six barriers. Each is a count that its producers raise and a wait drains. Loads that keep their order share one barrier. (Cited from knowledge: the ptxas execution model at gh.evko.io/crucible-notes. Also the control codes of the maxas assembler, github.com/NervanaSystems/maxas/wiki/Control-Codes.)
- **Measured** on the part. Take a barrier set by an operation whose result is back in a measured count. Nothing ever releases it, and a wait on it does not return. `sass_control_safe` sets none on such an operation. `cubin_safe` refuses one that does (its rule 5).
  - Take a pair that a link writes and the next link loads through. A read too soon reads it before it is back, and the load ends on an illegal address. The early read is legal, and the address that it reads is none of the question's.
  - Written by `IMAD.WIDE.U32`, the part refuses the load at stalls 1 and 2, and answers it from 3.
  - Written last by `IADD3.X` (`wide_add`) or `MOV` (`wide_pack`), it refuses at 1 to 4, and answers from 5. That is `pairs stall`, over each load that the stick holds, with 18 probes a writer.
  - Each other pair read too soon answers apart, and the part never refuses it.

The gate (`cubin_safe`) reads a turn by its key, and a straight key is not a legal instruction. The key names the operation at bits 0 to 11. The operation's own layout can refuse what the other bits hold. Where the machine file holds no form of a key, the gate passes a turn of it on the key alone. An encoding that only the operation's layout refuses then falls through.

**The disassembler reads each question first.** Before a round reaches the part, NVIDIA's disassembler reads each question, off the part (`imp protocol cross`, `src/cu/transpiler/vendor_bin_layouts/nvidia`).
- The carrier (`orior_cubin_run`) writes each container with the part taken out, and the disassembler reads it back.
- On the live run, the app keeps from the part a question that it calls an illegal instruction, or a control transfer at the position. That holds whatever the gate read.
- The disassembler names no operation, and nothing that it says enters a form. The gated list is only the exact encodings not to ask.
- The app reads a round's forms in two passes: the turns of each form, then the register-runs that its turns find. Neither reaches the part before the disassembler reads it (`imp protocol learn`).

**Runs follow the fields.** The app gathers the turned bits into runs, cut where the fields that the part's `.ksc` names end.
- Two adjacent turned bits are one run where one field holds both. Where fields nest, the narrowest counts.
- They are also one run where no field holds either.
- A guard's bits and a destination's are two runs, and the register pass reads each as its own (`khw_runs_gathered`, checked by `turning_check`).

**Each round reads as the app makes it.** A round made from the answers before it reads as the first does. A question withheld only for a register past its kernel's count goes again, with the count that clears it. That changes how it goes out, and not what it asks. Each hold and each count is a line of the teacher's trace (`run_channel.h`).

**Rule 13: the constant bank.** Where the app pulls the part's tables (the vendor's tables), the gate reads each instruction through the vendor's own instruction set. It holds back an instruction of a class that reads the constant bank where it reads:
- a bank other than 0, the parameters' bank. A container of ours carries a section for that bank alone;
- or a word that ends past that section's size.

The offset operand is an immediate of the width that the `FORMAT` gives it, `SImm(17)`, with its sign bit counted. The class's field holds the operand's upper bits. The bits that the field leaves below it scale the field's value.
- A field of fourteen bits holds the offset in words of four.
- One of sixteen, the loads' `LDC` and `ULDC`, holds the bytes.

The read is as many bytes as the class's size operand says. That is `/SZ_U8_S8_U16_S16_32_64("32"):sz` in the `FORMAT`, where the field chooses among them. It is four where the class names none.

The app reads the section off the container beside the code section, `.nv.constant0.<kernel>`. That is the pattern container's, as the vendor's compiler sized it, with the parameters' words inside it (`cubin_safe/constant.c`, `tables/nvidia_read.c`, checked by `constant_check` and `tables_read_check`). Thus the app holds back a turn of a constant operand's offset bits before the part. It does not let it fault the part with an address.

**Rules 2 and 3: control from the tables.** Where the app pulls the tables, rules 2 and 3 read each encoding's class off them as well. They hold back an operation named as a control transfer or a wait, whatever the machine file's form calls the encoding (`class.c`). The kernel's own places go to the gate as forms with no operation of their own. Its self-branch at the position, a loop with no end, is thus withheld. It does not time out, and does not fault the part.

**Rule 14: register conditions.** Rule 14 reads each class's own conditions on its registers off the tables: `OOR_REG_ERROR` and `MISALIGNED_REG_ERROR`. It holds back an encoding that fails one: a register out of range for its width, or a 64-bit pair on an odd register. Examples are `IMAD.WIDE.U32 R7` and `ULDC.64 UR7`. The disassembler reads them with no complaint, and the part faults on them.

The reader judges a condition over the class's fields by operand. It uses the registers' own constants, the register counts and the size operand's choices. It passes over one that names anything else (`tables_class_legal`, checked by `tables_read_check`).

**Two pipes.** These two are the vendor's pipe: its text, read before the app asks the part. Ours is what the part answered, as the learned files hold it:
- the forms of the `.khw`;
- the answers and the refusals of the `.ksc`;
- the ruleset of the `.krs`, the record of the `.kqr`, and R over them.

The verdict's rule names which pipe withheld a question, for a comparison of the two. **Measured** on the RTX 3070, sm_86: of the add's 93 turns, the app holds one back. That is the flip of bit 91, an illegal encoding that the gate's key passed. The part learns the form with that one withheld, and no reset (`orior_khw_learn`, kept in `sm_86.khw`).

### P10. Absurdity from a part of a set (Q19)

A set of files E holds entries, and a relation R over entries holds of E or does not. R has a witness where

  R(E) ⇒ R(E′) for every E′ ⊇ E

and it is then a verdict on any part of a set that holds the entries that it names. Take a relation of absence: no entry of E gives the name x. It holds of E, and of no E′ with a file that gives x. Read on a part of a set, it is open. No read of a part decides it, and we know of no whole set.

- **With a witness:** these relations have one. The one or two entries that each names are its witness.
  - a name given twice, or the same text under two names;
  - a construct that is one form under a new name;
  - names one word apart, with texts the same but for their modifiers;
  - a form that opens another's literal operands, or a construct that reaches itself;
  - a parameter never written, or a place that no parameter takes;
  - a form with no text;
  - a register's numeric name where a fixed register gives it a name;
  - a row given twice, or a name that the schema does not name;
  - a form that takes another count of parameters than the schema says.
- A classification's counts and classes stay within their file. The app reads that file whole, and it is their witness.
- **Open:** a construct's line that writes a name that no entry gives, and a name of the schema that no entry gives.
- **Asked of the part:** forms f and g put on cases K are two operations where f(k) ≠ g(k) for some k in K. That k is the witness on each K′ ⊇ K.
  - Where f(k) = g(k) for each k in K, their sameness is a relation of absence over the cases. It is open on each K short of each case. |K| is its reading, as the survivor count is (Q11).
  - The text witnesses sameness, and the part witnesses difference. No answer of the part confirms two names as one operation. No difference of texts confirms two operations.
- **The reading of a part:** an R with a witness reads 1 where R(E), and gray where not. A relation of absence reads 0 where the set gives the name, and gray where it does not. A whole set would leave no gray, and we know of no whole set.
- **Maps:** for each name that L gives, the map from language L to L′ holds one of three:
  - one text with another name in L, and two in L′ (breaks);
  - two texts in L, and one in L′ (collapses);
  - given in L′ as another type of form: nop, err or construct (type).

  The entries that each names are its witness. A name that L′ does not give is open (absent). **Measured** (Q19): 32 with a witness, and 0 open, each way between cu's set and sass's.
- **The bridge:** each language maps once, to `Lstar.klq`. A map between two languages reads through it: M_L′⁻¹ ∘ M_L. Thus n languages take n maps, where pairwise they take n·(n − 1).
  - **Measured** (`imp protocol write bridge`, `cu.klm` and `sass.klm` with 151 keys each). Take the 41 names of the direct map between cu's set and sass's. The two maps find each of them through the bridge, each way.
  - Through the bridge, 6 more names each way are one text with another on one side, and two on the other. The other side gives one of the two as another type. The direct map reads that as type alone.

### P11. The ruleset, derived ask by ask (Q4, Q11, Q18, Q19)

A ruleset gives each position σ one form, and each fact of the part one number. Both come from relations put to the part, whose right side the host computes. They go one case at a time, and P1 reads each answer. Nobody writes a value by hand. A number enters as the host's answer to a case, or as the part's answer to an ask. Each walk over a number runs until the part says no.

**The ask.** A form f goes on a case k, beside the host's answer, h(k):

  `f(k) = h(k) ?`

The part gives one of four answers:
- Alike, where f(k) = h(k).
- Apart, where it gives another word.
- Refused, where it ends the run as an illegal instruction, an illegal address, or a launch out of resources.
- Nothing, where no answer comes back.

Alike is truthy, and the other three are falsy.

A case where the C of the host traps, or has no definition, carries no h(k). That is a divisor of 0, the least value over −1, and a shift by the width or past it. The app reads and keeps the part's answer to such a case, and it gates nothing (`refused_<n>` in the host program that `orior_klq_identity` writes). The app judges each in the operand's own type: a `signed char` divisor put 0x100 is a divisor of 0.

**What the host computes.** Each integer question that a slice holds, each task of register pressure, and each question that the engine writes a chain for. A check holds each chain asked of the part against h, on each case.

**The cases.** Each operand goes through 18 values:
- 0, 1, 2 and 3;
- the edges of each width: 0x7F, 0x80, 0xFF, 0x100, 0x7FFF, 0x8000, 0xFFFF;
- 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF, 0x100000000, and the three edges of 64 bits.

With a third operand of two values, a two-operand form meets 18 · 18 · 2 = 648 cases.

The steps run in order, and each takes what the steps before it found.

**Step 1. The width (Q18).** Before any value gets a register:

  `read(put(0xFF)) = 0xFF ?`  `read(put(0xFFFF)) = 0xFFFF ?`  `read(put(0xFFFFFFFF)) = 0xFFFFFFFF ?`  `read(put(0x1FFFFFFFF)) = 0x1FFFFFFFF ?`

The width w is the widest put that comes back whole. The next one comes back cut at w. Once add stands (Step 2), two more asks must agree with it:
- x doubled from 1, `x ← x + x`, reads 0 at the w-th double, and at no double before it;
- `0xFFFFFFFF + 1 = 0 ?` is alike where w = 32.

Where the three do not agree, no ask goes past this step. **Theory.**

**Step 2. Add, by the descent (P2).** The candidates are each form that the machine file holds in a two-operand position, with operands filled by their types. The descent puts first the case that the most candidates fail. Five candidates and add, on four cases:

| case | h = add | or | xor | and | take | mul |
|---|---|---|---|---|---|---|
| `1, 1 → 2 ?` | 2 | 1 | 0 | 1 | 0 | 1 |
| `0, 1 → 1 ?` | 1 | 1 | 1 | 0 | 0xFFFFFFFF | 0 |
| `1, 0 → 1 ?` | 1 | 1 | 1 | 0 | 1 | 0 |
| `0xFFFFFFFF, 1 → 0 ?` | 0 | 0xFFFFFFFF | 0xFFFFFFFE | 1 | 0xFFFFFFFE | 0xFFFFFFFF |

- `1, 1 → 2 ?` fails all five, and it goes first. The carry out of the low bit is what add holds, and no bitwise form holds.
- `0, 1 → 1 ?` and `1, 0 → 1 ?` fail a form that drops an operand.
- `0xFFFFFFFF, 1 → 0 ?` fails a form that saturates at the top, or carries into a 33rd bit.
- On the ladder's candidates, the descent places one or two cases a relation. Each impostor fails at the first or second (**proved**, Q4). The survivors are S(add), and their count is a reading (Q11).
- At 2w a value is two words, and a form of 2w is a pair of forms of w. `0xFFFFFFFF, 1 → 0x100000000 ?` fails a pair that adds its two words apart (0). The high word takes the carry out of the low.

**Step 3. Take.** `1, 1 → 0 ?`, `0, 1 → 0xFFFFFFFF ?`, `1, 0 → 1 ?`.

- `1, 1 → 0 ?` fails add (2) and or (1). xor answers 0, and stands.
- `0, 1 → 0xFFFFFFFF ?` fails xor and or (1), a form that takes the operands swapped (1), and one that saturates at 0 (0).
- f(0, 1) ≠ f(1, 0) witnesses that the form does not commute. Add and each bitwise form commute.
- At 2w, `0x100000000, 1 → 0xFFFFFFFF ?` fails a pair that takes its two words apart (0x1FFFFFFFF). The high word takes the borrow out of the low.
- −a is 0 − a in a's type, put to take as `0, a`. No form of its own gets an ask for it.

**Step 4. Divide.** `0, 1 → 0 ?`, `1, 1 → 1 ?`, `3, 2 → 1 ?`, `0xFFFFFFFF, 2 → ?`, `1, 0 → ?`.

- `3, 2 → 1 ?` fails a form that rounds (2).
- `0xFFFFFFFF, 2` is 0 as a signed divide, with −1 over 2 cut toward 0. It is 0x7FFFFFFF as an unsigned divide. A form that rounds down gives 0xFFFFFFFF. One case separates the three.
- `1, 0` and `0x80000000, 0xFFFFFFFF` signed carry no h(k). The part's word on each stays at the key, with the form that gave it.
- Two forms that give two words there are two operations (P10). C leaves the case with no definition, and thus either holds as the position's form.

**Step 5. Shift.** `1, 31 → 0x80000000 ?`, `0x80000000, 31 → 1 ?` right, `1, 32 → ?`.

- `0x80000000, 31` right is 1 as an unsigned shift, and 0xFFFFFFFF as a signed one. That separates the logical shift from the arithmetic one.
- `1, 32` carries no h(k). A form that clamps answers 0, and a form that wraps answers 1. The case keeps the two apart as operations, and gates neither (Q17: NVIDIA's `.W` wraps, where the precept wraps too).
- Each case with an h(k) has a count under w, and its low word holds the count. A count stored in two words goes as its low word, and each case with an h(k) answers the same.
- At 2w, `0x100000000, 1 → 0x80000000 ?` right fails a pair that shifts its two words apart (0). The low word takes the bits that the high word lets go.

**Step 6. Compare, and the select that reads it.** `0, 1 → 1 ?`, `1, 0 → 0 ?`, `1, 1 → 0 ?`, `0xFFFFFFFF, 0 → ?` for less-than.

- `1, 1 → 0 ?` fails less-or-equal (1).
- `0xFFFFFFFF, 0` is 1 as a signed compare, and 0 as an unsigned one.
- A test and the select that reads it are one word, asked as one (Q19). The select is the kernel's own store: the store after the position, guarded by the predicate that the position writes, `@P0 ST [R4.64], R7`.
  - It stores the second word where the test holds. It leaves the record's fill word where it does not.
  - P0 is false at the position for each lane that reaches it.
- A question goes out plain, and reads against the register relations.
  - One that answers none, and leaves the second word in place on each case, leaves the stored register untouched.
  - It goes again with the store guarded, and reads against the predicate relations: `same`, `less`, `at_max`, `more`, `at_least` and `apart` (`ladder_predicate`, `khw_round_related`).
- A predicate form's turns and register pass go in the guarded kernel. The app reads its runs off its own encoding, with no question.
  - The predicate field that holds P0 is the answer's place.
  - The register fields that hold the position's registers are the words' places, in the order that the form reads them.
- The vendor's writer names it by the test that the relation reads (`mnemonic_nvidia.tsv`). That is `LT` `LE` `GT` `GE` `EQ` `NE`, `U32` where it reads the words as unsigned, and the join `AND`. Its predicate operands come in the vendor's order.
- The ruleset writer writes it as the schema's test word: `test_word_ge` and the rest, and `test_signed_word_ge` where it reads the words as signed (`frame_forms.tsv`).
- ISETP joins its test to a second predicate, and the join is part of the form. On sm_86 the test goes to bits 81 to 83 and the joined predicate to bits 87 to 89. Bit 90 is the not of that predicate, and bit 74 is the join: AND at 0, OR at 1. The guarded read reads the test alone only where the join keeps the test as it is: PT under AND, !PT under OR.
- A seed put with the store guarded takes its predicates from a form of its key in the machine file (`khw_predicates_listed`). P0 goes to the answer's place, and the form's bits go to the predicate with no place. PT in 87 to 89 alone keeps the seed's bit 90 and bit 74. A seed with the join `AND !P3` then reads `AND !PT`, which is never true, and it answers no relation.
- NVIDIA's listing writes 305 seeds `.AND`, 21 `.OR`, 3 `.AND.EX`, 3 `.OR.EX` and 8 `.U32.AND`. `05f02270`, `ISETP.EQ.AND P0, PT, R8, R3, !P3`, and `06f22270`, `ISETP.EQ.AND P1, PT, …, !P5`, answered none. `04702670`, `ISETP.EQ.OR P0, PT, …, !P0`, settled. The `.EX` seeds `04702710` and `00702310` read the high half of a wide compare and stay `copy`, which is right.
- The protocol asks for the bits of the join, and nothing names them by hand. A turn at a true case moves the answer at bit 90 and at no bit of the join. Under PT, AND and OR give the same test. A turn at a false case moves the answer at bit 74, because OR with PT writes the second word.
- The turns pass therefore turns a predicate form over three kinds of case of its relation, in this order (`khw_predicate_case`). The first kind is true over words that differ, as before. The second kind is true over equal words. The third kind is false over words that differ, and its kernel writes nothing: the answer is the unwritten word. A case of the third kind never has the unwritten word as its second word. A relation true over no case of words that differ gets its turns from the second and third kinds.
- A tie round follows the register pass, which reads a predicate form's runs off its encoding (`khw_fields_tied`). The candidates are the one-bit runs with no place, other than the guard's (`khw_tie_candidates`). The round turns each candidate together with the bit past the joined predicate, with the store guarded. It asks this over the form's first true case and its first false case. A pair that answers as the form on both cases, the second word and then nothing, is a tie (`khw_ties_read`). The round then gives both runs the tied type.
- The working set writes a tied run's type `t` after its place. The machine file writes `!` in the place column, under the operand of the predicate that the bit joins: `3:74-74:!;3:87-89:-;3:90-90:!`. The vendor's writer prints nothing for a tied run, as for a flag. The assembler leaves the bits of a tied run as the form's encoding has them.
- The seed takes the neutral predicate of its join from the ties. `khw_predicates_listed` first looks for a form of the seed's key that has a tied not bit. Where no form has one, it takes the first form of the key. PT goes into 87 to 89. Bit 90 takes the form's bit, and turns once for each other tied bit where the seed and the form differ. An OR seed against an AND form thus reads `OR !PT`, and an AND seed reads `AND PT`.
- The seed keeps its other tied bits, and with them its own join. `turning_check` holds the three kinds of case and the reading of the tie round. `relation_check` holds the three seeds against a machine file of the check's own: `05f02270` and `06f22270` to `03f02270`, and `04702670` to `07f02670`. `naming_check` holds the stored runs.
- The joined predicate is the predicate run with no place, outside the guard, that a one-bit run with no place follows. The ISETP form of sm_86 also has a predicate run with no place at bits 77 and 78, and no one-bit run follows it. The tie round (`khw_tie_candidates`), the seed (`khw_predicates_listed`) and the vendor's writer (`khw_form_store`) take the joined predicate by this rule, and the run at 77 and 78 takes no tie. `turning_check`, `relation_check` and `naming_check` each hold a form of the part's shape with the run at 77 and 78.
- The final mode of the vendor's writer begins from the machine file as the pass found it. It puts the forms of the pass beside those forms. The learn keeps that file as the pass begins (`khw_machine_kept`) and appends it to the run as `machine_found.txt`. The writer reads that blob (`khw_machine_begun`). A form of the pass with the shape of a found form takes the place of that form. Thus a pass that leaves its machine file keeps each form that an earlier pass verified, as `naming_check` holds.
- The registers pass puts again each classified predicate form of the working set with no tied run (`khw_forms_untied`). An earlier pass can classify a form before a tie round reads it. The first stage of a predicate form queries nothing. Thus the form costs only the questions of its tie round. A form whose tie round ties nothing comes again in each registers pass. `relation_check` holds the list.
- The pair round pairs only a one-bit run. It does not pair a join bit inside a wider run, as bit 75 in the run 75 to 76. It does not read a join that the XOR of two bits makes.
- **Measured** on sm_86, the seed pass from query190 over the ISETP seeds of NVIDIA's listing (`learn seed isetp_eq.sass --leave none`, query191). The pass asked 100 seeds, and 20 answered a relation and entered the working set. `04702670` settled as `07f02670`, `same`. `05f02270` and `06f22270` answered `copy`, because no form of their key had a tie yet. The `.EX` seeds `04702710` and `00702310` answered `copy`.
- **Measured** on sm_86, the turns, registers and seed passes, each `--leave all`. The turns pass (query195) turned 18 forms in 13162 queries. The registers pass (query196) wrote 51 forms over the 47 that it found, and tied no form that an earlier pass classified. With `khw_forms_untied`, the registers pass (query197) tied bits 74 and 90 of `07f02670` under the predicate at 87 to 89, in 128 queries. The seed pass (query198) put 12 seeds again with the store guarded, and all 12 answered a predicate relation. Over that machine file, `khw_predicates_listed` puts `05f02270` and `06f22270` as `03f02270`, as `relation_check` holds against the part's `.khw`.
- **Measured**, `write krs --leave all` over that machine file: `sm_86.krs` holds `test_word_eq where left right = ISETP.EQ.AND {left}, {right}, {lane_number}, P1, {where}, PT`. It comes from the `same` form of key `820c`, and no other line changes. The assembler writes PT in the guard of a line with no guard. The join bit of that form is in the run at 74 to 76. `{lane_number}` writes 0 there, and that is AND.
- A bool is a relation, and no narrow cast: `(bool)v` is [v ≠ 0] over the whole of v. `0x100000000 → 1 ?` fails a flag of the low word alone (0). A byte or a halfword is right to read that.
- A flag read as a word and tested against 0 is the flag: [select(p, 1, 0) ≠ 0] = p on each case. The round trip is a cost to rank (P6), and never a gate. A reader that does not hold it reads each nested conditional again, for each reading of the one around it.

**Measured**, Steps 2 to 6 on sm_86: the engine's chain for each question that the host computes, 441 of them, answers alike on all 648 cases. None answers apart. Among them are:
- the 64-bit add, take, bitwise forms, not, negation, and both shifts right, each in the two words of NVIDIA's listing;
- each comparison glued to a second test by `&&` or `||`;
- each select over a bool.

**Step 7. Two forms, one position (P10).** Forms f and g in one position go on K. The first k with f(k) ≠ g(k) closes the pair as two operations. That k stays at the key as its witness.

A pair alike on each k in K stays gray, with |K| its reading. A case closes a pair once, and a closed pair gets no second ask (P5).

**Step 8. The bound in place of a counterexample.** An L* learner asks whether a conjecture is the machine. When it is not, the learner gets a case apart. The part gives no such case. K stands in for it, as a test suite does ([learning_a_ruleset.md](../../thought_experiments/engine/learning_a_ruleset.md)).

An operation on words holds no state, and so the bound is on cases, and not on states. A form is exact on K, and gray past it. A two-operand form of 32 bits has 2^64 cases. Only an added case finds a form apart on a case outside K. **Measured** at 16 bits: 55 forms on all 65,536 cases, against the integers of the host ([learning_a_ruleset.md](../../thought_experiments/engine/learning_a_ruleset.md), Status).

**Where the questions have bounds.** Each step asks only what the step before it can hold. Each bound is a place where the ruleset is gray. Read off the stick's 1016 questions:

- **The cases.** An operand meets 18 values, and no other. None goes between 0x100000000 and 0x7FFFFFFFFFFFFFFF. No case finds a form that is apart only there (Step 8).
- **The C of the host.** A case where it traps, or that it leaves with no definition, carries no h(k). Nothing checks the part's answer there (Steps 4 and 5).
- **The types of the host.** The host computes integers alone: 436 questions. Float and double, 398 of the 1016, go to nothing. No form of a float position comes out.
- **The reading of the engine.** A question that the engine cannot write through cu.krs goes to nothing: 166, besides the float ones.
  - 35 have no reading. 33 of them are a quotient or a remainder, which sm_86's ruleset gives no form for (`err word_div`).
  - 66 are calls or elements that cu.krs gives no form for: 30 atomics and 34 statements.
- **The run channel.** A question carries as many cases as a launch gives threads, up to the 2^20 that the host fills. The run tool gives each case a thread.
  - Each ask of the protocol puts all 648 cases that the host computes.
  - The register walk holds each probe to each of them. It reads the last register, R252, over 35 asks: 9 alike, 20 refused, and 6 that the gate withheld.
  - `KLQ_TRACE` writes each ask and its answer.
- **The slices.** A context that no two questions of the host hold goes to nothing: 762 of 1113.
- **Two words.** A 64-bit form goes as two forms of 32 bits, as NVIDIA's listing writes it. The width that would ask it is Step 1, theory.
- **The walks.** The register walk starts below the top of the field, 255. The threads stop at the 2^20 that the host fills cases for (Step 9).

**Step 9. The part's numbers, walked until it says no.** These relations are over a number n, and not a word. Each holds below a bound, and the part refuses it past it:

  holds(n) ⇒ holds(m) for every m < n

and the walk reads one bound, the greatest n that holds.

- **The last register.** `holds(R_n) ?`: a chain register, written and read back, with the new name R_n, in a kernel that declares 255. The control gives it the least number that nothing uses.
  - The walk goes down from the top of the field below RZ. RZ is the name that the field's top gives the register that reads 0.
  - The part refuses n = 254 and 253 as illegal instructions, and 252 is alike: last = 252.
  - **Measured** on the RTX 3070, sm_86 (`orior_klq_identity register`, kept in `sm_86.ksc` as `run answers 000000fc register last`).
- **The launch.** `run(r, t) ?`: t threads a block, doubled from 1, with r registers declared. The part refuses past a bound at each t, and the walk reads it. On sm_86, task 1006:
  - answers at each count of registers that the walk put, up to 255, in blocks of up to 256 threads;
  - answers at 128 in blocks of 512, and gets an out-of-resources refusal at 129;
  - answers at 64 in blocks of 1024, and gets a refusal at 65;
  - gets an invalid-value refusal for a block of 2048 threads at each count (`orior_klq_identity curve`, `curve.txt`).

  That bound is the part's answer, and nobody writes it anywhere. The host bounds only the threads that it fills cases for, 2^20 in all (`CUBIN_RUN_THREADS_MAX`, `cubin_run.c`). **Measured.**
- **The soonest read.** `alike(w, s) ?`: a chain where the very next link reads writer w's result. Each stall is the longest, and w's stall is s.
  - The stall runs the other way: holds(s) ⇒ holds(t) for each t > s. It holds at 0 on each pair that the part answers. Stall 0 is not zero cycles.
  - Each stall from 0 to 15 of each pair goes in one round, on up to three probes. The soonest is the least s from which each longer stall answers alike.
  - **Measured** on sm_86 (`pairs stall`, kept in `sm_86.ksc` as `run answers <s> stall <writer> <reader>`):
    - integer, logic, compare and select pairs: 4;
    - `IMAD` into `LOP3.LUT`, `PRMT` and `SHF.R.S32.HI`: 5;
    - `IMAD.WIDE.U32` into `IADD3`: 5, and into a load: 3;
    - `ISETP.GE.U32.AND` into `EXIT`: 13;
    - `IMAD.WIDE.U32` into `STG.E.64`, and `IMAD` into `ISETP.GE.U32.AND`: alike at each stall.
  - A pair that no chain of ours holds gets a probe in the arrangements of the `.kdm` that hold it, written at their operator's link. Both rotates, `SHF.L.W.U32.HI` and `SHF.R.W.U32`: 4.
- **The fewest registers.** `alike(T, r) ?`: task T run with r registers declared. The walk takes r up from the count of registers that the chain names until alike. It halves it down until not, at one thread a block.
  - A container that declares d gives code R0 to R(d − 3), as the last register gives at d = 255.
  - **Measured** on sm_86: the part refuses chains that name up to R21, R69 and R197 at 22, 70 and 198 declared. They answer at 24, 72 and 200.
  - A chain that names up to R13 answers at 8 and at 1. Under some count, the part gives a container more than it declares.

**Step 10. The cost of a task, by the bounced sustain.** c(r, t) is task T's cost, read over 100 launches, at r registers and t threads. The carrier reads it on the timer register where the part named one. Else it reads two stamps of the part's nanosecond clock, in steps of 1024 ns. Both count time and not cycles, and the part's core clock is not constant (the ladder's words, the costs). A task of milliseconds is well above that, and a form of a few cycles is not (P6). The ask is

  `c(r, t) ≤ hi ?`

against a band B = [lo, hi] read at the fewest registers:

- An ask inside B sustains it. B holds after 5 asks in a row land inside it, with no widen.
- An ask past B is falsy only where it lands past B twice, with a baseline ask between them that lands inside B. Where the baseline strays, B widens to hold it, and the count starts again.
- knee(t) is the least r with c(r, t) past B. A bisection over r finds it. That reads one bound, where c(·, t) past B holds of each r above it.
- The walk takes each t, doubled from 1 until the part refuses the launch (Step 9). The curve of a task is its knees against t. **Measured** on task 1006 at one thread: 1.80 ms up to r = 128, 2.11 ms at r = 129, 3.04 ms at r = 192.

**Step 11. The ruleset.** For each position σ, P6 ranks the survivors S(σ) of Steps 2 to 7. The position gets c_1 where m_c2 − m_c1 > s, and keeps its form where not. Steps 1, 9 and 10 give the part's numbers: the width, the last register, the bound on a launch, and each task's knees. Each stays with the part and the size of its read (Q10), in the part's `.ksc`.

### P12. Categories, and the coherence set C* (P10, P11)

The ruleset L* of one known language is finite. The language holds finitely many forms, and P11 decides each on finitely many cases. The set of all of them is not finite:

  L_all = {C*, L_1, L_2, …}

C* is our coherence. It holds the categories that we understand. Each is a pool of questions, split from the others by what its questions ask. Our coherence has limits, and C* runs past them toward the edge of human coherence. Where we have no category, the system answers for itself.

| set | category | meta |
|---|---|---|
| N_Lγ | negation | core logical & semantic operations |
| O_Lγ | operation | core logical & semantic operations |
| C_Lγ | comparison | core logical & semantic operations |
| L_Lγ | qualifier | core logical & semantic operations |
| Y_Lγ | causality | core logical & semantic operations |
| CO_Lγ | concession | core logical & semantic operations |
| J_Lγ | control | execution & state control |
| W_Lγ | switch | execution & state control |
| S_Lγ | statement | execution & state control |
| U_Lγ | unknown | execution & state control |
| X_Lγ | exception | execution & state control |
| D_Lγ | descriptor | attributive & data elements |
| M_Lγ | modifier | attributive & data elements |
| R_Lγ | range | attributive & data elements |
| V_Lγ | vector | attributive & data elements |
| K_Lγ | quantity | attributive & data elements |
| G_Lγ | timing | temporal & scheduling actions |
| H_Lγ | schedule | temporal & scheduling actions |
| Z_Lγ | sequence | temporal & scheduling actions |
| B_Lγ | verb | metadiscourse & linguistic scaffolding |
| ME_Lγ | meta | metadiscourse & linguistic scaffolding |
| P_Lγ | punctuation | metadiscourse & linguistic scaffolding |
| A_Lγ | anaphora | metadiscourse & linguistic scaffolding |
| DE_Lγ | deictic | metadiscourse & linguistic scaffolding |
| EG_Lγ | exemplification | metadiscourse & linguistic scaffolding |
| CL_Lγ | clarification | metadiscourse & linguistic scaffolding |
| T_Lγ | transition | interaction & context management |
| I_Lγ | input | interaction & context management |
| Q_Lγ | query | interaction & context management |
| F_Lγ | feedback | interaction & context management |
| E_Lγ | evaluation | interaction & context management |
| EM_Lγ | emphasis | interaction & context management |

**A category.** A category c is a pool of questions Q_c. It has its own cases K_c, its own answerer h_c, and its own bounds. The answerer h_c is the host where the host computes c, and nothing where it does not.

The pools split the questions, with each question in one pool:

  Q = ⋃_c Q_c,  Q_c ∩ Q_d = ∅ for c ≠ d

The app learns each pool as L* learns a language (P11): an ask a case, and K_c in place of a counterexample.

**Open-ended.** We know of no whole set of categories (P10). An added category is a pool, asked as the others are. A question that no category holds stays gray, and never goes away. The flow keeps the unknown.

**Relational: never wrong, never whole.** Each question at its root is a relation over forms and cases. An answer with a witness holds on each set with the entries that it names (P10). An added category, case or language never undoes it, and a concept read so is never wrong. A relation of absence stays gray on each part, and no reading is ever whole.

**The language bounds itself to the answerer's rules.** A form enters a ruleset only where the part answers it (P7, P8). What the part refuses, what it never answers, and what no category asks stay gray. The ruleset is the answerer's rules, as far as the questions reach.

**We fill part of C*.** The filled part is each category with an answerer and a reading. We build to fill more. Each form that the part answers is a form to build the next question with (P8).

**Measured**, the stick's categories on sm_86. Each category is a pool. A question counts as:
- written where the engine reads it through cu.krs;
- checked where the host computes it;
- alike where the part answers it as the host does, on all 648 cases.

| category | questions | written | checked | alike |
|---|---|---|---|---|
| operator | 171 | 131 | 131 | 131 |
| conversion | 110 | 72 | 72 | 72 |
| test | 90 | 90 | 90 | 90 |
| compound | 88 | 64 | 64 | 64 |
| single math | 87 | 0 | 0 | 0 |
| double math | 86 | 0 | 0 | 0 |
| unary | 78 | 64 | 64 | 64 |
| casting intrinsic | 71 | 0 | 0 | 0 |
| single intrinsic | 41 | 0 | 0 | 0 |
| integer intrinsic | 37 | 0 | 0 | 0 |
| atomic | 33 | 0 | 0 | 0 |
| double intrinsic | 28 | 0 | 0 | 0 |
| statement | 19 | 1 | 1 | 1 |
| warp | 17 | 0 | 0 | 0 |
| memory | 13 | 0 | 0 | 0 |
| built-in | 13 | 11 | 0 | 0 |
| conditional | 11 | 9 | 9 | 9 |
| pressure | 10 | 10 | 10 | 10 |
| sync | 9 | 0 | 0 | 0 |
| call | 4 | 0 | 0 | 0 |
| all | 1016 | 452 | 441 | 441 |

Each bound of P11 is a row of this table. A category with no answerer, the float ones and the intrinsics, holds nothing. The category built-in has its writes, and no check: the host computes no built-in. None is apart. Each question checked answers with no error, and each other question stays gray.

**A float category's answerer.** The host gives a float question no single answer, only what exact arithmetic gives. For two operands of width w, the host computes the exact value v of the operation on exact numbers. Its two neighbors of width w bracket it: down(k) ≤ v ≤ up(k). The ask is a relation over the bracket:

  `f(k) ∈ {down(k), up(k)} ?`

- A part's answer outside the bracket is apart: a wrong operation on each part.
- Inside it, the part's own rule chooses the end. Read across the cases, the ends that it takes give its round: to the nearer with ties to even, or toward 0. Nobody writes a round by hand.
- A v that the bracket holds exactly, down(k) = up(k), is a case with one answer. It gates as an integer case does.
- The exact double is a mantissa and an exponent, m · 2^e, with each lane its own exponent. Its sum, difference and product are exact. Its cut to width w keeps both ends (`edouble_record`, `includes/base/exact_types/integerfloats/edouble`).
- **Theory.** The float categories hold nothing until the stick's float questions go out this way.

### P13. The sets, open-ended, and what they collapse (P2, P5, P10, P11, P12)

Each set below is open. We know of no whole set (P10). An added entry gets the same asks as the others.

- **The categories.** C* = ⋃_c c, and a category is a pair c = (asked, answerer).
  - The asked side is gnascor's thing and doing words, the tables of [gnascor.md](../../../src/cu/transpiler/gnascor.md). It is also the sets of our coherence below, which those tables file among their thing, doing and gluing words.
  - Each such set has the name `<n>_coherence`, with a stem that says what it holds.
  - The answerer side is one of the types below.
  - Each category has a clear operational line. Where two categories blur, the blur is another category.
- **The tree.** The sets are nodes of one tree of linked nodes. Each node is one equality test. Each set is the node of all beneath it, a set of sets where it holds others.
  - A node with more than two members is a binary tree in the first-child, next-sibling form. The first link goes down into the set, and the next goes to the member beside it.
  - A sibling link between two members is their negation.
  - The statement is a fact that one node holds and several parents read. It is one node, with a link from each, and the tree writes its answer there once.
  - A fact of more than one part is a set of its own, with each part a member. A set that holds two types of thing is a clump, and it splits into a set for each.
  - A set needs no name. Its relation is its identity, the concept below.
- **The metas.** The metas are internal nodes. Each says why an entry sits where it does.
  - A pair hangs from each meta that its tests read.
  - The tree writes each meta above the set that the pair reads into.
  - The sets are our coherence. A language reads through them by its relational map to them alone.
  - `unknown_coherence` ends each set. An entry that no answer read further down stays there, as a member of each set beneath.
- **The 25 pairs.** Read on this tree, the 25 pairs that are one text but for a modifier fall as follows:
  - 15 edges of the statement;
  - 6 edges across the line from an equality to an order;
  - 2 edges within order: swap, and strict against inclusive;
  - 2 duals.
- **The decoder.** It reads all 15 into `statement_coherence`. Two readings of the same bits under two statements agree wherever each value that the link reads fits each statement. That is below the top of a byte read as signed. A pair alike on each such case, and apart past them, is the statement's.

  The values are those that the part holds at the link. A put with no read of them reads into no set.

```
equality_coherence                every ask: f = g over K
├─ concept_coherence              a product whole, hashed: one concept whatever names it
│  └─ unknown_coherence
├─ structural_coherence           a meta: one form the other with a parameter bound
│  ├─ bound to RZ                 zero is eq at RZ, negative is lt at RZ, mul is mul_add at RZ
│  ├─ bound to a literal          word_from_byte is word_bitand at 0xff
│  └─ unknown_coherence
├─ syntactic_coherence            a meta: two operations, one meaning written twice
│  └─ unknown_coherence
├─ intent_coherence               a meta: ours, imposed, the patterns we write in
│  ├─ literal                     a value a form writes of its own: 0x20, the warp's size
│  ├─ carrier                     the thread's index, the case's index, the bound, the addresses
│  └─ unknown_coherence
├─ pragmatic_coherence            a meta: a meaning the launch gives, y and z of an index or an extent
│  └─ unknown_coherence
├─ data_quality_coherence         a meta: answered, and the cases cannot make the product whole
│  └─ unknown_coherence
├─ noise_coherence                a meta: a row both alike and apart, decided outside the form's reads
│  └─ unknown_coherence
├─ folding_coherence              internal: our coherence checked against itself
│  └─ unknown_coherence
├─ comparison_coherence
│  ├─ equality_coherence          eq, ne, zero, nonzero: no statement
│  │  └─ unknown_coherence
│  ├─ order_coherence             lt, le, gt, ge, negative: a statement
│  │  ├─ strict, inclusive        lt and le, gt and ge: apart at a = b alone
│  │  ├─ operand swap             lt(a, b) = gt(b, a)
│  │  └─ unknown_coherence
│  └─ unknown_coherence
├─ operation_coherence            a value computed: shift, add, multiply, bitwise, at any width
│  └─ unknown_coherence
├─ commutative_coherence          one value with the first two sources either way round
│  └─ unknown_coherence
├─ verb_coherence                 a doing word: load, store, move, copy, a special register read
│  └─ unknown_coherence
├─ statement_coherence            one node, linked from thing words, modifiers and orders
│  ├─ sign                        signed_, .S8 and .U8, SHF.R.S32 and .U32, ISETP .U32
│  ├─ width                       byte, halfword, word, wide, .64, .128
│  └─ unknown_coherence
├─ qualifier_coherence
│  ├─ memory promise              .CONSTANT
│  ├─ flag join                   _and, _or
│  ├─ guard                       if, unless: linked to the control's condition
│  ├─ exclusion                   atomic
│  ├─ scope                       STRONG, GPU, SYS, CTA, SM
│  ├─ cache                       EF, EL, LU, NA, LTC64B, LTC128B
│  └─ unknown_coherence
├─ modifier_coherence
│  ├─ dual                        and, or
│  └─ unknown_coherence
├─ negation_coherence
│  ├─ bitwise                     not
│  ├─ arithmetic                  neg
│  ├─ predicate                   !, unless
│  └─ unknown_coherence
├─ witness_coherence             known at a third form's link: both forms answered there, alike or apart
│  └─ unknown_coherence
├─ range_coherence
│  ├─ halves                      low, high
│  ├─ chain position              first, middle, last
│  ├─ sides                       left, right
│  └─ unknown_coherence
├─ vector_coherence
│  ├─ level                       thread, block, grid, warp
│  ├─ position, extent            idx, dim
│  ├─ axis                        x, y, z
│  └─ unknown_coherence
├─ timing_coherence
│  ├─ stall                       the soonest a result is read, a barrier and a wait, .reuse
│  ├─ operation                   each form's time, the curve's knees (Step 10)
│  ├─ vector                      the delta of a register, a lane, an operand of a case
│  └─ unknown_coherence
├─ control_coherence
│  ├─ transfer                    exit, return, a branch
│  ├─ loop                        the way back to a loop, the loop's label
│  ├─ condition                   if, unless: one node, linked from the qualifiers' guard
│  ├─ target                      label
│  ├─ dispatch                    a state's next, state_dispatch, state_next
│  └─ unknown_coherence
├─ switch_coherence
│  ├─ structure                   open, body, close
│  ├─ declaration                 declare_*
│  ├─ note                        note
│  └─ unknown_coherence
└─ unknown_coherence
```

- **When a language reads.** A language reads through our coherence where its program builds. Written from the rules that the query read, it answers alike with the host on each case. `unknown_coherence` empty at each node of the program's path is the same condition.
  - Where the program does not build, one of two things holds. The question had a malformed shape, and the part refused the ask as written. Or an entry that the program needs is still in `unknown_coherence`. The query then runs another cycle.
  - L* stays open. We know of no whole set (P10). An added language brings its entries in at `unknown_coherence`. A built program closes the path that it reads, and no other.
- **Each cycle ends.** A cycle ends in one of three ways, and each has a bound:
  - An entry moves down a node, and a path of the tree is finite.
  - A question comes back malformed, refused, nothing or withheld. Its path stops with the part's reason.
  - A built program answers apart at a case, and that case moves an entry. R holds each ask, and no ask goes twice.

  The cases K_c grow to test our coherence, each added by the descent (Collapse 4). A run grows only by the added cases. Where a program does not build, the query says which of the three stopped its path. It names the question to put otherwise, the node still in `unknown_coherence` to ask next, or the case and the link where the program answered apart.
- **Folds.** `folding_coherence` is internal: our coherence checked against itself. Where the tests grow past what the cycles settle, the app reads the tree for tests that answer one another. It factors out each, and asks it once.
  - One ask at a node answers both members that a sibling link joins. Its negation is the other.
  - `lt` answers `gt` across the swap.
  - The statement gets one ask at its node, and each parent that links it reads that answer.
  - `zero` is `eq` at 0.

  What folds is the tests across nodes. No entry and no answer goes away. The decoder writes `folding_coherence` above each pair whose concept another pair shares: one ask answers both.
- **Each set.** Our coherence is these sets, with `equality_coherence` the root of all of them. The decoder writes:
  - as the sets that a pair's answers read it into: `qualifier_coherence`, `modifier_coherence`, `statement_coherence`, `negation_coherence`, `witness_coherence` and `unknown_coherence`;
  - as the categories that its two texts read it into before any ask: `comparison_coherence`, `equality_coherence`, `order_coherence`, `operation_coherence`, `commutative_coherence`, `verb_coherence`, `range_coherence`, `vector_coherence`, `control_coherence` and `switch_coherence`. All sit beneath its verdict, in the order of the tree.
  - beneath them, `concept_coherence <hash>` and `intent_coherence <value>...`;
  - above them, as its metas: `structural_coherence`, `syntactic_coherence`, `pragmatic_coherence`, `data_quality_coherence`, `noise_coherence` and `folding_coherence`.

  A text settles nothing. A pair that the texts read into a category, and that no answer reads into a set, is in that category's `unknown_coherence`. The decoder writes it with both. `timing_coherence` has a name and its line below, and no test writes it yet: its tests are the timed asks. A set grown from answers, and named by no word, has its concept as its key.

  An entry is a member of each set and each meta that a test reads it into. Each membership is a light of its own on the switchboard. A pair read into two sets goes beneath both, and never folds into `unknown_coherence`. It is in that set only where no test reads it into any.
- **The concepts.** `concept_coherence` holds the concepts. Each is a product: whether the two forms write one value or two on each case. It is a function of the values that the form reads there: alike, apart or both, at each combination of them. The decoder writes it beneath the pair as `concept_coherence <hash>` (`concept_product.h`).
  - The values are the part's own, read at the form. The app cuts the carrier just before the form for each value that it reads. It cuts it just after it for each form's product, and stores the value in place of its answer.
  - A concept cares for nothing that made it. The links of a carrier before the form and after it are deltas of their own. A product read through any carrier is the same, where the values are those of the cases.
  - A product is a concept once it is whole: a row at each combination of those values. A register and its `.hi` count as one wide value. A part of a product is not yet any one concept.
  - The query puts the pair on, past its first case apart, at each link that reads the form in a new shape. It goes until the product is whole, or the query puts or steers off each branch.
  - The walk takes the links in bands of one delta, the nearest first, and each band is a steer. It is truthy where a put in it adds a row that came back one way: signal. It is falsy where its puts add none, or only rows that came back both ways: noise.
  - A truthy band steers on to the next. A falsy band past the first case apart steers off each farther one.
  - The cycle loops while the product is not whole and a branch stays. It ends where it is whole, where the question has a malformed shape, or with each branch put.
  - A product that the question's cases leave short of whole goes again at each new shape. It goes over each combination of the values of the cases, with all three operands through them, run by run.
  - The app takes the form's reads in the order that it names its parameters. A parameter that the chain binds to a literal reads as that literal. Thus each carrier of the form reads one set of values. A parameter inside `[` and `]` says where the form reads, and is none of them.
  - Two pairs of one product are one concept, whatever names them and whatever language wrote them. A word, where one exists, is a key on the identity, as a language's `.klm` keys its names to the bridge.
  - `signed_word_shr` is one such. A right shift of a signed word is a concept, whatever chain holds it.
- **The rounds.** Each pair goes in a thread of its own. The pairs take turns in the order of the bridge. Each runs until it asks, or until the app puts it.
  - Once each pair left asked, the round's asks go to the part together (`run_channel_put_many`).
  - The mundane ones go in one process. Each dangerous one goes in a process of its own. That is a stand-in that reads or writes memory through an address, or sends control elsewhere.
  - A mundane ask that the part refuses ends its process, and its end is its answer. The asks after it go again.
  - No ask of a round waits on another's answer. A pair asks its next only once its last has an answer. What depends on an answer goes in a later round.
  - A round is a pass, and the rounds loop while a pair stays to put.

  Each mode plans its questions in tiers the same way. Each question that waits on no answer but the tier's before it goes to writing before any goes out. A tier is one round.
  - `cost` is one round: each arrangement's check and its clock, and each link's clock alone (6140 questions).
  - `stall` is two: each chain at the longest stalls, then each stall of each probe of each pair. That is 5058 questions, 43 s, with the record that answers what it holds.
  - A round goes 1024 questions to a process, for the memory that each holds while it goes.

  The part's query record, `sm_86.kqr`, keys each answer by its question's identity. That is its code, registers, shape, launches and cases. An ask of a stored identity gets its answer from there, in this cycle or any later one. The earliest identity of a chain gets one ask, and reads from the record after that. The record ends with each pair and its verdict. An open pair is the question for a further pass.
- **The choices.** The log gets each choice that a put makes at a link, as `choice <flags> <link>`. The flags come from the trace's table (`includes/file_defs/klq/query_trace.tsv`). An OR joins those that hold there into one word:
  - a link that nothing reads after, or the carrier's own;
  - written as it was, with no assembly, steered off, or of a known shape;
  - alike, apart or refused;
  - the put's own end: a const stop, or a stand-in parameter with no argument;
  - also the put's end: a stand-in that the ruleset cannot write, or a form at no link.

  The table is the only place that names a flag. `orior_klq_identity` and `orior_klq_decoder` both read it. The decoder writes the choices of each put. For each pair that the part answered nothing of, it writes how many of its links carried each flag: the question for a further pass.

  **Measured**, seed 1, for the twelve pairs that asked nothing:
  - `thread_idx_x` and `block_idx_x` are at 441 links, each the carrier's own. Their `y` and `z` forms, and each extent, are at no link.
  - `wide_pack` and `wide_from_word` are at 22, all the carrier's own.
  - `wide_mul_word_add` against `wide_mul_word` is at 882 of the carrier's own, and 10 that the stand-in writes as they were.
  - `test_wide_ne` against `test_word_nonzero` gives a parameter no argument, either way round.
- **The lower witness.** Take a pair whose puts asked nothing either way round, with neither form at a link that carries the cases. It goes at the links of a third form. That is the first of the bridge's keys whose parameters name each parameter of both, and that is at such a link (`witness <form> <form> <third>` in the log).
  - Both forms go in at each of its links, with the arguments that its link gives by name. The part answers both over the cases. A check holds the two answers against each other. Thus f and g on K are two operations where f(k) ≠ g(k) for some k (P10).
  - A pair that the lower witness answered, alike or apart, has an answer. The decoder reads it out of `unknown_coherence` into `witness_coherence`.
  - The first case apart closes the pair, written `closed <link> <case>-><first>/<second>`. Alike on each case leaves it open, with its count of cases.
  - The walk passes over a link of a known shape. It also passes over one whose write reaches nothing that the part answers, where both stand-ins answer as the chain did.
  - Two forms that read nothing but the register that they write answer the same at each link. The first link left answers them.
  - A parameter that gets no argument at the third form's link takes one through the pair's binding: what the other form writes in its place. Two stand-ins that the binding writes as one text ask nothing.

  **Measured**, seed 1:
  - Ten of the twelve pairs that asked nothing go at `word_add` or `word_mul_add`. Nine close, and one stays open, alike.
  - `wide_pack` against `wide_from_word` goes at `word_copy`'s links through its binding: `low` is the other's `from`, and `high` is `RZ`. At the 4 links that reach what the part answers, it writes as `wide_from_word` writes. It stays open, since only a link with a `high` other than `RZ` parts them.
  - `test_wide_ne` against `test_word_nonzero` names parameters that no third form gives, and no binding joins them.
- **The intents.** `intent_coherence`, a meta: our intent, imposed. We know the patterns that we write in. A value that a form writes of its own says what the form is for: `MOV R12, 0x20` writes the warp's size.
  - The carrier's own links are intent of the same type. They are the thread's index, the case's index, the bound and the addresses. The app reads them off the shape that each carrier of ours has.
  - The decoder writes the values that a pair's two forms write, as the ruleset gives them, beneath it: `intent_coherence <value>...`.
  - Each goes to the pair's product with each case value. The warp's size against a copied word agrees only where the word is 0x20. The pair is then a qualifier's, with 0x20 its qualifier.
  - A value that the chain binds into a form's parameters is the chain's, and enters no concept.

  Intent steers where the query looks, and settles nothing. An entry stays in `unknown_coherence` until an answer reads it down. That set is a member of each set, and thus imposed intent never poisons it.
- **The structures.** `structural_coherence`, a meta: one form is the other with a parameter bound.
  - The app reads the two texts token for token, with each parameter a marker.
  - Where one writes a literal in place of a parameter of the other, and each other token is the same, the two are one structure.
  - `test_word_zero` is `test_word_eq` with its right operand `RZ`, and `test_signed_word_negative` is `test_signed_word_lt` at `RZ`.
  - `wide_from_word` is `wide_pack` with its high word `RZ`, and `word_from_byte` is `word_bitand` at `0xff`.

  The query puts such a pair with the parameter bound. Each of the stand-in's parameters takes what the form writes in its place. The log gets the binding beneath the put: `binds <parameter>=<literal>`.
- **The syntaxes.** `syntactic_coherence`, a meta: the two forms are two operations, with first words apart up to the first `.`. It is one sense written twice. `thread_idx_x` is `S2R`, and `word_copy` is `MOV`.
- **The pragmatics.** `pragmatic_coherence`, a meta: both forms read what the launch gives. That is a thread's or a block's number from a special register, or an extent from the constant bank below the parameters. Each means what the launch makes it.
  - Our launches have one axis, and no question reads `y` or `z`. No form across axes is at a link of its own that carries the cases.
  - The lower witness puts each pair at a third form's link instead. In a launch of one axis, `y` and `z` read 0 and 1.
  - Their sense is the launch's. `vector_coherence` holds them once launches of more axes go out.
- **The data's quality.** `data_quality_coherence`, a meta: the part answered the pair, and the cases could not make its product whole. The product needs a value that no case reaches as loaded. `word_mul_add` against `word_mul` reads its addend off the third operand of a case, which holds two values.
- **The noise.** `noise_coherence`, a meta: a row of the product came back both alike and apart. Something outside the values that the form reads decided it.

  `thread_idx_x` against `word_copy` agrees where the word read is the lane's own index. Which case a lane holds is the carrier's choice. Signal is the small part, and noise the large. For each set, the decoder writes:
  - its pairs, and those that a whole product names;
  - the rows of their products that came back one way, against those that came back both ways.
- **The qualifiers.** `qualifier_coherence`, a category of C*: a statement x that qualifies the result of a statement y. It is the condition under which y's result holds. The ask puts y with x against y alone.
  - On each case where x holds, the two answer alike. On a case where x fails, y's result does not hold. A pair of them closes only at a case where x fails.
  - `LDG.E.CONSTANT` against `LDG.E`, as `ld.global.nc` against `ld.global` in PTX, qualifies a load. The qualifier is that nothing writes the memory it reads while the kernel runs. The C of both is one text.
  - Each carrier holds that. Thus the two answer alike, and the pair stays open. It closes only on a carrier that breaks it, which the C leaves with no definition.
  - A load's chain says whether it may be const: a store to the memory that it reads. Once the chains have their order, each load's slice settles it.
  - The put stops at its first link alike, and the question stays open. Where the rest of a chain fails, the pair goes again, for a lower identity to witness it.
  - A flag glued to a test qualifies it the same way. `test_word_nonzero_and` against `test_word_nonzero` closes at a case where the flag fails. So do `if` and `unless` on a doing word, and `atomic`, where no other thread comes between.
  - The statement x is a condition, a flag. Take an operand that one form names and the other does not, which carries a value. Examples are the value that `word_copy` copies, or the addend of `word_mul_add`. The result comes from it, and it qualifies nothing.
- **The modifiers.** `modifier_coherence`, a category of C*: a word that changes what a form reads, writes or does. The ask puts the form with it against the form without it.
  - Where the two differ, both results hold, and a pair of them closes at its first case apart.
  - `global_load_signed_byte` against `global_load_byte` closes at `0080:00a0`, and `signed_byte` is the thing that it reads.
  - A modifier qualifies nothing.

  Take each pair of `Lstar.klq` whose two forms are one text but for their modifiers. It is an entry of `qualifier_coherence` or of `modifier_coherence`, and its close case sorts it. A case where x fails is a qualifier's. A case where both results hold is a modifier's. A pair open on each carrier is a qualifier's.
- **The vectors.** `vector_coherence`, a category of C*: a word whose answer changes with where a lane sits, and the shape of its launch. It never changes with the case. The words are `thread`, `block`, `grid`, `idx`, `dim` and `warp`, each taken at `x`, `y` or `z`. The ask goes over launch shapes, and not over K.
  - The texts read a pair into it where either form reads a thread's or a block's number, or an extent. They read it into `pragmatic_coherence` as well, where both do.
  - The lower witness put them at a link of `word_add`, in launches of blocks of 256 threads.
  - `block_idx_z` and `block_idx_y` answer alike on each case, both 0 in a launch of one axis, and stay open.
  - Each other pair across axes closes at its first case apart:
    - `thread_idx_y` and `thread_idx_z` against `thread_idx_x`, at the second lane;
    - `block_idx_y` and `block_idx_z` against `block_idx_x`, in the second block;
    - `block_dim_y` and `block_dim_z` against `block_dim_x`, 1 against 256;
    - `grid_dim_y` and `grid_dim_z` against `grid_dim_x`, 1 against 3.
- **The ranges.** `range_coherence`, a category of C*: a part or a place, a description of range. It says which piece of one whole a form gives: `low`, `high`, `first`, `middle`, `last`, `left` and `right`.
  - The parts of one whole put together give the whole, an entry of I (Collapse 3).
  - `word_mul_low` with `word_mul_high` is `wide_mul`. `word_add_first`, `word_add_middle` and `word_add_last` are a chain of one add.
  - The texts read a pair into it where either form names a parameter at its `.hi`. That works a wide value in its pieces, the low word first and the high after it.
- **The comparisons.** `comparison_coherence`, a category of C*: a relation between operands that gives a flag. The words are `lt`, `le`, `gt`, `ge`, `eq`, `ne`, and against 0, `zero`, `nonzero` and `negative`.
  - Entries of I tie each to the others: lt(a, b) = gt(b, a), ne = ¬eq, and `zero` is `eq` against 0.
  - Five pairs are each a comparison against an operand, beside the same comparison against 0. They are `test_word_ne` and `test_word_nonzero`, `test_word_eq` and `test_word_zero`, `test_signed_word_lt` and `test_signed_word_negative`, `test_wide_eq` and `test_wide_zero`, and `test_wide_ne` and `test_word_nonzero`.
  - The first four are `structural_coherence`, put with the operand bound to `RZ`. Each closes at a case whose operand is not 0. `eq` against `zero`, and `ne` against `nonzero`, of a word are one concept.
  - The last is a wide against a word, two lines against one, and no token read joins them. It holds two sets, and the statement is the line between them.
  - The texts read a pair into `comparison_coherence` where both forms set a flag by a `SETP`. They read it into `equality_coherence` beneath it where each tested condition is `EQ` or `NE`. They read it into `order_coherence` where one is `LT`, `LE`, `GT` or `GE`.
- **The equalities.** `equality_coherence`, a part of `comparison_coherence`: a distance from n of 0 or not 0, with n any value. That is `eq` and `ne` at the other operand, and `zero` and `nonzero` at 0.
  - It needs no statement of reference. Two words are equal under each reading of their bits, and gnascor's tests have no signed row for any of them.
  - Equality is purely relational, and maps directly to the relational assembly.
  - Each verdict of the protocol is an equality over cases, alike or apart. Collapse 1's integer case is f(k) = h(k).
- **The orders.** `order_coherence`, a part of `comparison_coherence`: `lt`, `le`, `gt` and `ge` at the other operand, and `negative` at 0.
  - Each needs a statement of reference for one thing to be less than another: a sign and a width. No answer gave one yet. Its entries are `unknown_coherence` until the part reads the statement out.
  - The statement is the delta between the two parts. `test_signed_word_lt` against `test_word_lt` is apart in the statement alone: `ISETP.LT` against `ISETP.LT.U32`.
  - The decoder reads the pairs apart in a statement, or across the line from an equality to an order, into `modifier_coherence`. There the statement is what moved.
  - The float bracket of Collapse 1 is order as well. The end that the part takes is its round.
- **The operations.** `operation_coherence`, a category of C*: a form that computes a value from its operands. That is a shift, an add, a multiply, a bitwise or a float operation.
  - An operation is one, whatever its scale. A shift of a bit, of a word and of many words is a shift. `signed_word_shr`, `word_shr`, `signed_wide_shr` and `wide_shr` are all of it.
  - The texts read a pair into it where either form's opcode computes. `IMAD.MOV`, which moves a value, stays apart.
- **The commutations.** `commutative_coherence`, a category of C*: a form that gives one value with its first two sources taken either way round. That is an add, a multiply, a least or a max, and an equality. It is also a bitwise table whose bits at a = 1, b = 0 and at a = 0, b = 1 agree.

  `LOP3.LUT` at `0xc0` is an and, and commutes. The texts read a pair into it where each instruction of either form commutes. One ask answers a form with its sources in both orders: a fold.
- **The verbs.** `verb_coherence`, a category of C*: a doing word that computes no value, tests nothing and sends control nowhere. That is a load, a store, a move, a copy, or a read of a special register. The texts read a pair into it where either form does one: `global_load_word` against `global_load_constant_word` is two loads.
- **The negations.** `negation_coherence`, a category of C*: a word that, taken twice, gives back what it got: x(x(y)) = y on each case. That is `neg`, `not`, a predicate's `!`, and `unless`, which is `if` negated.
  - On the tree, a negation is the sibling link between the two members of one node.
  - The decoder reads it off a pair of forms of a flag that name the same operands, and answer apart whatever the link reads.
  - That is each case apart, or apart only where words that the link does not read decide it.
- **The timings.** `timing_coherence`, a category of C*: each time that the part gives, kept in one place.
  - The stall is the soonest read of a result. The walk takes it down on the part (Step 9), with the barriers and the waits that hold a read until its result is back (P9).
  - The app reads an operation's time off the curve of a task: its knees against the registers and the threads (Step 10).
  - A vector's time is the delta of one step along it. The simplest asks go in orders drawn from a seed, with one more register, lane, or operand of a case. The delta between the orders is the cost of the step.
  - Nobody writes a time in. Each is a delta between orders or between steps. A time that no answer gave yet is `unknown_coherence`.
- **The vectors of an ask.** An ask enters the part through its vectors: a register, an address, a lane. That is the registers that it declares, and the operands of a case that its code loads. It is also the lanes that it goes over, a case a lane.
  - Its magnitude is how much of each it takes.
  - The query asks the simplest first, at the least magnitude: the registers that its chain names. It walks up only where the part refuses the least, and answers the most.
  - Carriers of one magnitude go in an order drawn from a seed. The delta between the orders is the cost that `timing_coherence` holds.
- **The controls.** `control_coherence`, a category of C*: what decides which form runs next, in its parts.
  - The transfer is the action: `exit`, `return`, a branch.
  - The loop is the way back, and the label that it goes back to.
  - The condition is what the action depends on: `if` and `unless`. It is one node that the qualifiers' guard links to, since a guard qualifies a result and conditions a transfer.
  - The target is where it goes: a `label`.
  - The dispatch is a state's next: `state_dispatch` and `state_next`, where a target clocks a lane a state at a time.

  The texts read a pair into it where either form exits, returns, branches, calls or sets a convergence.
- **The switches.** `switch_coherence`, a category of C*: a word that no case reads, which places the forms that a case does read. That is `open`, `body`, `close`, `note`, `declare` and `start`. Taken out, one changes no answer, or refuses the whole program. It never moves one case. The texts read a pair into it where either form holds no instruction, with nothing that ends at a `;`.
- **The unknowns.** `unknown_coherence`, a member of each set of our coherence: an entry that no answer read into a set. It can be anything. Thus it is a member of all of them until an answer reads it into one. It is the gray of P1. A pair of `Lstar.klq` that the decoder reads into no set goes as `unknown_coherence` beneath its verdict.
- **The cases.** K_c for each category, grown by the descent (Collapse 4).
- **The identities.** I, relations between texts. The text is the witness of each. A check holds both its sides against each other on the part over K (P10). Each is an entry of `Lstar.klq`: `text_identity <text> = <text>`.
  - Its sides are functions, as the stick's manifest writes them.
  - Its verdict sits beneath it. It closes at the first case where the host or the part answers its sides apart. It stays open, with its count of cases, where both answer them alike on each case.
  - A name of the bridge carries its stem, then what it is: an identity or an address. The identities that a slice of two questions carries are `slice_identity <address>`.
- **The compositions.** Chains of forms, a category whose cases are its links' cases (Q19).
- **The record.** R: each ask with its answer, and the part and the size of its read (Q9, Q10). An ask that R holds gets no second put.
  - Its rows sit in the part's `.ksc` (`ksc.oracle.tsv`). The keys are the hashes of its code, its cases and the host's answers to them, and its registers and shape.
  - Its word is the host's place of the first case apart, `ffffffff` where each case is alike.
  - A timed ask is a sample of its own, and goes each time.
  - An ask that the gate holds never reaches the part. R keeps it censored, with the gate's reason. It puts it again under each rule of the gate's own, which reads it afresh as its rules stand. It holds it only where the vendor's reader called the encoding illegal. That verdict is the vendor's, and stays (`run_channel_recorded`).

| answerer | relation | read by |
|---|---|---|
| the host, exact | f(k) ∈ [down(k), up(k)] | P1, P2 |
| the part alone | holds(n) ⇒ holds(m) for every m < n | the walk, Step 9 |
| the part's clock | c(r, t) ≤ hi | the bounced sustain, Step 10 |
| a model holding state | f(k_1 … k_n) over sequences, a stated bound on states | none yet |

The last row is the stick's memory, atomic, warp and sync questions, 72 of them. A per-lane relation does not reach them. They ask a sequence of an answerer that holds state. They are exact only up to a stated bound on its states ([learning_a_ruleset.md](../../thought_experiments/engine/learning_a_ruleset.md)).

**Collapse 1. One relation for each exact answer.** The host gives an exact value, bracketed at the result's width w. Each ask of it is f(k) ∈ [down(k), up(k)].
- An integer case is a bracket of one word, down = up, and the ask is f(k) = h(k).
- A float case is a bracket of two ends. The end that the part takes is its round (P12).
- A case that the C of the host leaves with no definition has no bracket, and gates nothing.

Equality, the bracket and the refused case are one relation at three widths.

**Collapse 2. One walk.** Take a relation over an ordered set that holds below a bound, and not past it. One walk reads it: the last register, the launch, the fewest registers and each knee. The walk steps or bisects to the bound. It uses the bounced sustain where the reading carries noise, and a band of 0 where it carries none.

**Collapse 3. Forms read through identities.** A form of 2w is a pair of forms of w, joined by an entry of I:
- add and take, by the carry and the borrow;
- the bitwise forms, word by word;
- a shift right through both words.

The app then reads the wide row of gnascor's table off the word row and I. It asks it of the part as a composition, in place of a form written by hand into each ruleset. The reader's own rules are entries of I as well. The reader looks them up in I, and does not carry them:

- [select(p, 1, 0) ≠ 0] = p
- −a = 0 − a
- a shift's count is its low word below the width
- (bool)v = [v ≠ 0] over the whole of v
- p ∧ q = q ∧ p, and p ∨ q = q ∨ p
- select(p, a, b) = select(¬p, b, a)
- a test glued to a flag is the test and a join, `test_*_and` and `test_*_or`

**Collapse 4. Cases and checks are one pool.** With K_c open, the descent that orders the cases (P2) also chooses the case to add. The open pairs of c are its candidates (P5). The added case is a case that most of them fail.

**The scheduler.** The gray entries of each set are its queue. P11's bounds are that queue, written out. Each turn:

1. R gives the gray entries.
2. The scheduler chooses the ask that settles the most of them, with the descent of P2 taken across categories.
3. The asker of its answerer puts it: the part, through the device daemon's admission, one ask at a time.
4. Its answer goes to R, and to each entry that it settles.

A process runs again only where an entry that it reads changed. A new category, case or identity is one more pool on the queue.

While the stick's questions share no case, an ask settles its own entry and no other. Each order of the queue settles as many entries. Once an ask settles more than one entry, the descent across categories chooses among asks. That entry can be a case added to K_c, an entry of I, or a composition.

- **Built**, the pairs' queue (`pairs pair`). The query record holds each pair's path, with the hash of what its put reads. It also holds its two forms' texts, the engine's chains and the host's answers.
  - A pair closed on its path, whose reads are as they were, counts as settled. Its verdict is the record's, and it gets no more puts.
  - Each other pair is gray: open, with no path, or with a read that changed. The rounds put the gray pairs alone.
  - Within a round, the ask that the most pairs wait on goes first.
  - Each put draws the order of its links of one magnitude from the seed and its own two forms. Thus no pair, put or settled, moves another's.
  - **Measured**, seed 1. The first cycle has no hash on the record's paths, and puts all 54 pairs. Among them are 123 asks that the record did not hold. The second settles 41, and puts the 13 gray pairs in 3 rounds. It asks nothing new, and writes the same bridge as the first.

**Cost, a curve in the answerer's unit.** The cost of a written form is what the answerer spends to give it, read off its curve (P6, Step 10). It is never its count of symbols. I gives the written forms that mean the same, and the curve chooses among them. Of two forms that I holds alike, the part spends less on the one written.

The cost falls on the step between adjacent forms. Two forms that keep their registers and their unit, and differ in a modifier alone, step more cheaply than two that move them. The fit of the curve is over pairs of adjacent forms. Those pairs are the context entries of `Lstar.klq`: the nearest link before and after that names a register that a link names.

- **Built**, an arrangement's cost (`pairs cost`). Take each arrangement of the `.kdm` whose nodes are words that `sass.krs` writes.
  - It goes at a link of its operator's word, in a chain of ours, with a check against the host.
  - The part's clock reads before and after it, with it written 16 times over its own result.
  - Two reads of the clock with nothing between come off. The unit is cycles, read from `SR_CLOCKLO` by the question itself, and no launch's time.
  - **Measured** on sm_86: all 2857 arrangements alike with the host, at 4 cycles a node.
  - The safe word stalls each link by its writer's soonest, whether the next reads it or not. Each operation that they use is soonest at 4. The cost counts nodes until a word stalls only where a link reads the one before it.
- **Measured**, R (`imp protocol pairs queue`): each chain that the engine writes and the host computes, put over all 648 cases.
  - 441 chains: 441 alike, 0 apart, stored in 282 rows of `sm_86.ksc`, a row for each distinct ask.
  - Put again, all 441 asks come from R, and none reaches the part.
  - The register walk's 29 asks that reach the part come from R the same way.
- **Built**, Collapse 1: the app reads each host answer as a bracket, one word or `down:up`, and each case as f(k) ∈ [down, up]. The host gives each integer question one word. Over all 648 cases, with no ask taken from R, the 441 chains answer alike as before.
- **Built**, Collapse 2: `walk_step` and `walk_halved` in `klq_identity.cu` read the last register (R252 over 35 asks), the fewest registers and each knee. Task 1006, walked again, gives the fewest at 1 register and its knees inside the spread of its times.
- **Measured**, the queue (`pairs queue`, the stick's manifest and R): 1016 entries. 441 read 1, 0 read 0, and 575 are gray, P12's table row for row. Of the gray:
  - 399 hold a float value;
  - 92 hold a call or element that nothing types, and 4 a name that nothing types;
  - 34 hold a statement that nothing reads;
  - 33 hold a quotient or remainder with no reading;
  - 11 hold a built-in that the host computes no answer to;
  - 2 hold a form of `sass.krs`, assembled with no reading of its operands.

  `<folder>/queue.txt` holds each entry, and what keeps it gray.
- **Measured**, I (`pairs text_identity`). Each side is a kernel of a stick of its own. nvcc lists it, and the engine writes it. The host computes it, and it goes to the part through R.
  - 164 identities of Collapse 3, over the stick's integer types and tests, with 280 sides.
  - All 164 are open: 160 on all 648 cases, and the 4 shift identities on 144.
  - Those 144 are the cases whose count is under the width. The host's C leaves the rest with no definition. Thus a shift identity has a witness only where its count's high word is 0.
  - Two false identities beside them, `int a + b = int a - b` and `unsigned int a ^ b = unsigned int a | b`, close at their first case apart.
  - No side that the engine writes answers apart from the host, and no identity closed on the part.
- **Measured**, the pairs (`pairs pair`). Each pair of `Lstar.klq` goes to the part through R. One form stands in for the other at each link of the engine's chains that holds it and carries the cases (`carrier_flow.h`). That is a link where a later link reads what it writes. The log writes its verdict beneath it.
  - Of 54 pairs, 36 close at their first case apart, over 620 asks.
  - Each goes at its carrier's least vector: the registers that its chain names. The walk goes up where the part refused that, and answered with each register declared.
  - Its carriers of one magnitude go in an order drawn from seed 1.
  - A link of the carrier's own carries no case, and nothing goes there. That is the thread's index, the case's index, the bound and the addresses.
- `global_load_constant_word` in place of `global_load_word`, the two apart in a qualifier alone, answers alike at 416 links over 259776 cases. It is open: the first entry of `qualifier_coherence`.
- The other 17 get no ask. No link that carries the cases holds them where the other form fits.
- `orior_klq_decoder` reads the log out of the query's `.qry`, where it sits beside the trace. It writes each pair's set beneath its verdict:
  - 4 in `qualifier_coherence`: `.CONSTANT`, and the three tests glued to a flag by `and`;
  - 15 in `statement_coherence`: the width and sign of a load, and the sign of a shift and of a test;
  - 10 in `modifier_coherence`: the comparison that a test makes, and `and` against `or`.
- **The product at the form.** Each closed pair goes on at the links of delta 0 until its product is whole. Each value that a pair's forms write of their own goes to its product.
  - That is 1649 asks at seed 1, and 1673 at seed 2.
  - The pairs carry 27 concepts. The two seeds read each set and each concept alike but one.
  - The four signed comparisons of a word against their unsigned forms, `ge`, `gt`, `le` and `lt`, are one concept. The four of a wide are another. Signed and unsigned order part exactly where the operands' signs part, whatever comparison reads them.
  - The warp's size against a copied word, and against a word of a wide, are one concept. They are alike only where the word is 0x20. Both are `qualifier_coherence`, with 0x20 their qualifier. That makes 6 qualifiers in all, and 19 unknown.
  - The thread's index against a copied word is whole at both seeds, and two concepts. The thread's index is a value of each lane, and which case a lane holds is the carrier's choice.
- **The metas.** With the metas read, and each structure put with its parameter bound, the run takes 1702 asks at seed 1. 41 pairs close, 1 is open, 12 get no ask, and the pairs carry 33 concepts.
  - 18 of the 19 in `unknown_coherence` hang from at least one meta.
  - 13 pairs in all are `structural_coherence`.
  - 3 are `syntactic_coherence`: `thread_idx_x` against `word_copy`, and the block's `y` and `z` read through a uniform register.
  - 9 are `pragmatic_coherence`.
  - 1 is `data_quality_coherence`: `word_mul_add` against `word_mul`.
  - 1 is `noise_coherence`: the thread's index again.
  - `test_wide_ne` against `test_word_nonzero` lights none, and stays in `unknown_coherence` alone.
  - 4 are `negation_coherence`: the complements `zero` and `nonzero` of a word and of a wide, `eq` and `ne` of a wide, and `ge` and `lt` of a word.
- The other 21 are `unknown_coherence`. That is the 17 with no ask, among them the indices of a thread and a block that no question reads as a value. It is also 4 pairs of two operations:
  - 3 are a value that the chain computes, against one that the launch gives: the warp's size or the thread's index;
  - 1 is a multiply-add against its product alone.
- **Theory.** These stay theory:
  - the reader that looks its rules up in I, and does not carry them;
  - the wide row read off the word row and I;
  - K_c, the cost curve over pairs, and the float brackets.

### P14. A system learned, and the writers that read it (P8, P9, P11, Step 9)

**The goal. The query protocol learns a system by its asks, and holds nothing about that system that it did not ask.** Each fact that a ruleset or a machine file states of a part is the part's answer to an ask. That is the forms that it holds, what each answers, where each form's operands lie, and when a result is ready to read. The protocol is the interface from the transpiler to any system. It is the same for each system, and nothing in it names a vendor.

**The split.**

- **The protocol asks.** Its code is `src/cu/transpiler/lstar`. The position, the relations over the cases, the fields of each form, the widen and the part's scheduler are all asks. Each answer goes to R, and to the part's files.
- **A vendor's writer reads.** Its code is `src/cu/transpiler/vendor_bin_layouts/<vendor>`. It takes what the protocol learned, and writes it in the vendor's container and vocabulary (`elf64_nvidia.tsv`, `mnemonic_nvidia.tsv`). That is the container that the system accepted, the file that keeps a part's forms, and the names that its compiler prints. Each writer is a thin switch, or a table that it picks from, and it asks nothing.
- **A fact that a writer holds and the protocol can ask is a value written by hand (P11).** It moves to the protocol as an ask.

**The app learns the part's scheduler, and that has nothing to do with the writers.** When a result is ready to read, what holds an instruction back until then, and for how long, are facts of the part. Its time is part of the system under study, as much as its forms are (`timing_coherence`).

- The ask for it is as P9 and Step 9 ask the soonest read. It is an ask over forms that the part already answered. R and the part's `.ksc` keep each answer.
- The app asks the places in an instruction that the part's scheduler reads, as it asks the places of a form's operands. The machine file keeps them beside those. So does it keep the instruction's size, and where its operation key lies. No constant names any of them.
- Each ask that learns the scheduler holds to P9's bound. A check holds it against what the part already answered, before it goes out. An ask that could hold a wait that the part never releases does not go out.
- The gate (`cubin_safe`) holds a question to what the part answered of its scheduler. Where the part answered nothing, it holds it to the scheduler as the kernel that the system accepted holds it.

**Work to do.**

1. `khw_learn.c` (`src/cu/transpiler/lstar/protocol/khw_learn`) asks the part where its scheduler and its operation key lie. The machine file keeps each answer. It reads none of `SASS_STALL_FIRST`, `SASS_WAIT_FIRST`, `SASS_WRITE_BARRIER_FIRST`, `SASS_READ_BARRIER_FIRST`, `SASS_STALL_LONGEST`, `SASS_WAIT_EVERY`, `SASS_BARRIER_NONE` or `SASS_OPERATION_MASK` (`sass_machine.h`). It reads none of the instruction's size.
2. Three jobs move from `khw_learn/` and `khw_write/` to `vendor_bin_layouts/nvidia`, each a picker over what the protocol learned:
   - the read of the kernel, its endings and its registers out of the container;
   - the keep of a form, and the write of the `.khw`;
   - the build of a form's name from the vendor's table.
3. `klq_identity.cu` (`src/cu/transpiler/lstar/protocol`) splits the same way. Its asks stay in the protocol. Each `sass_*` and `cubin_*` call that it makes moves behind a vendor's writer.
4. `cubin_safe` reads its rules on the scheduler from the part's answers in the machine file and the `.ksc`.

- **Theory.** No part of P14 exists yet.

## The protocol

**the query protocol** is the form of each ask, and derivation consists of it. A question put to a target is an address, a qualifier and a cost bound:

    [ ADDRESS ] -> ( QUALIFIER ) -> [ MEASURED COST ] -> BINARY RESULT (1 or 0)

The address names the target: a memory address, a URI, an API endpoint, an LLM context key, a register. The qualifier is a binary question asked at it, phrased to demand a state validation and never a data payload. Thus one loop can ask a part and a service the same question. The cost bound is the most that the target may spend to answer. No hand writes that field.

**The bound is unbound first.** An ask with no bound returns the cost instead of a bit: a measurement, never a verdict. The spread of those costs is the baseline, and the baseline is `.knf`. Each bound after that is relative to it. No absolute figure ever enters the machine.

Bind a query to `$10ms` by hand, and you write a scale into the machine. At each other point, the engine has an optimization against any scale. The unbound pass derives the figure, and does not choose it.

So the protocol is two passes of one ask.
- The unbound pass returns a cost, and tells us where to go. Expand a cheap address. Chain or prune an expensive one.
- The bound pass returns the bit, and a branch consumes the bit.

An address that is not there, a false qualifier, a timeout, an error and too many cycles all read 0 at that point. What separates them survives in the baseline, and not in the bit.

The unbound pass has to record two things.
- A watchdog stop is not a cost reading. It is a censored sample. A baseline built with no mark on them reads low.
- A baseline taken once goes stale the moment the host's load changes. Thus the reference ask goes beside the real one, with a measurement in the same conditions. That is the same way the shuffled emission order leaves nothing to tell measurement from work.

**The baseline buys chain slices.** A chain carries a cost, and one number for a whole chain names no part of it. Put the unbound ask at many cuts of the chain. The per-link costs come out of the readings together, each measured in the same conditions as the rest. A chain is then a profile and not a total, and the expensive link gets a name instead of an inference.

The order of the asks decides whether that works at all. `utils/maint/engine/measure_check.py` measures the arithmetic.
- A subtraction of adjacent cuts puts the noise of two measurements on a quantity the size of one link. One link is the quantity under the floor.
- The recovered cost carries 1 + 12543/12800 floors squared of noise, against a signal of 1. That orders 56 + 9692/41993% of link pairs correctly, where a coin orders 50%.
- Repetition, descended level by level, orders more pairs at 6400 repeats of each cut: 97 + 143/181%.
- The order of the asks fixes it for far less than that.

**The emission order is not a shuffle. It is a carrier.** A shuffle throws away what it scrambled. The asker knows this order, and it tells the part nothing. The part has no way to separate a measurement from work. Each answer still decodes, because the order is in the record.

Build it so that each ask covers half the links, and any two asks overlap on a quarter. The answers then come apart exactly. One ask then informs each link at once, in place of one link.
- The squared gain over one link at a time is (links + 1) over four.
- That is 1 + 15541/35219 at 3 links, 4 + 31188/189499 at 15, and 60.2291 + r/d at 255. It grows with the chain.
- Nothing beats the bound on what one answer can carry. A known order reaches that bound, and one ask at a time does not. The whole gain is that difference.

A known order also beats a drawn one, and by more the further out the reading is:
- 4 + 883/1053 times at the median worst-link error;
- 31 + 37/135 at the 95th, and 145 + 5/6 at the worst of 400.

18 of 400 drawn orders do not come apart at all, and cost their whole pass. An engine that answers each time has its worst case as its bound. By construction, a known order has the same worst case each pass.

**Where links contend, the costs stop their sum, and the solve does not say so.** It returns plausible per-link numbers with the contention folded into them. What the fit could not account for stays flat, while the answers go wrong by a factor of two. A term for contention's own shape catches it.
- Contention grows as the square of how many links an ask covers. The links themselves grow as the count.
- Thus an order that sweeps that count separates the two. An order that holds it at half gives the difference nowhere to appear.
- The term notices at 88%, where the leftover notices none of it. The same solve then takes the damage back out.
- It costs one more unknown, and not one more ask.

Cross-branch comparison follows from that, and it is the reason why the app keeps all the arrangements. Each arrangement that produces an operator is a branch, and each branch slices into the same relation. A comparison of them link by link gives the best path for a given problem. It replaces one arrangement that suits nothing in particular. A chain that reads worse as a total can hold the cheapest link for the job. Only a sliced reading can see it.

The rest of the protocol, the pair states and the mnemonics that the bits resolve to, is in [gnascor.md](../../../src/cu/transpiler/gnascor.md). The table above holds each step of it, what backs it, and the run behind its status. A step changes status there and nowhere else.

**The gate is the engine's own descent.** Each candidate arrangement is an alignment, and a relation's cases are the needle.

orior's descent places the case that prunes the most, and stops where the best case prunes nothing. The survivors are its answer. The host plans the descent against arithmetic that each system that computes agrees about. A target gets only the cases that it placed.
- That is a steer on what we know to be true.
- Survival is a conjunction, and order cannot change a conjunction.
- A plan that steers badly costs speed, and never a wrong survivor: gate then rank, in the engine's own words.

A chain measures cost, never a single operation. One operation sits under the noise floor, and a chain clears it by fifteen times. The chain also takes the bias out. A primitive that reads worse by itself, and is right for a job, then wins that job.

An operator is a chain of primitives, and the chain can change its arrangement. The app keeps each arrangement that produces the operator, with its cost. A job takes the one that suits it, in place of one arrangement that suits nothing in particular. A person who writes a compiler by hand affords one arrangement for each operator, because a person has to write it. Nobody writes these, and thus the best for an application is always available.

## Open

1. **Nothing reads the written forms that the part gives.** The app searches the part for a one-instruction form of each precept and each ladder relation. It writes each arrangement of the `.kdm` from them, runs it, and reads it back (the forms searched, below). `L*` is still written by hand.

   **The rulesets come off NVIDIA's compiler.** `sass.krs` and `ptx.krs` come from it. `src/cu/transpiler/vendor_bin_layouts/nvidia/scaffolding/monolith_forms.sh` asks each form that the record programs' lanes decide, in one program between tags. A question with a number goes again with another. It builds the program once, and reads each block back into a form.
   - `ptx.krs` comes from the PTX of questions in `c.krs`'s text.
   - `sass.krs` comes from the listing of questions in `ptx.krs`'s own text, put to `ptxas` as inline PTX.
   - A carry goes in through `add.cc` and out through `addc`. A predicate goes in through `setp` and out through `selp`.

   **Which form a ruleset takes.** A form goes into the ruleset when each question of it reads whole and alike. It must also assemble against the machine file, and be no longer than the ruleset's. Each other form keeps its text, and `monolith_forms.md` says why. Nothing runs on the part.
   - The compiler can store a test's predicate as its negation, with each instruction left an ISETP anded with PT. There the app turns each comparison over, and keeps a chain through .EX whole.
   - A reading that drops a `.hi` that the ruleset names stays as it is.
   - A question with a number outside an address goes a third time, with the number loaded, which the compiler cannot fold. That reading, assembled with the number in its place, decides where the two written-in ones do not.
   - The written-in questions can read apart only between sets of banks: a register added as IMAD.IADD, and a number as IADD3. There the reading that assembles for each set stands.
   - A number in a 64-bit position goes whole, with its high word the alternate of its low.

   **Folded probes.** A probe classifies a form only where the number that it varies shows in the answer.
   - A numbered probe whose number the answer does not carry is one that the system folded. It settles nothing, and a value that the system cannot fold decides instead.
   - The test names no value. The system decides which numbers it folds. The part's `.ksc` keeps them, on the compile channel.
   - A settled form must still assemble for each number of its asks, folded probes counted. Else a reading drawn from register operands alone is no form of an operator. That holds where the ask puts a literal in a position that it cannot encode.

   **Signedness.** A reading can differ from the ruleset only in an operation's signedness, with the SASS on the same word. There the system compiles both to one machine code. The reading is the ruleset's form: `word_mul`'s `mul.lo.s32` is the ruleset's `mul.lo.u32`. The `.ksc` keeps the form that the system answers alike, beside its folds.

   **The count.** Of 55 forms over 440 questions, 43 of `sass.krs` and 18 of `ptx.krs` are the reading. These keep the rest out:
   - No question reads a copy. In a straight run, the allocator names a copy's two words as one register. That leaves `word_copy`, `word_set`, `sign_set` and `wide_unpack` nothing to read.
   - `sign_select` and `wide_select` take a number in either of two positions, and `SEL` takes one only in its second. No one text assembles for each number asked.
   - `ptx.krs` reaches `launch_load_wide` through a generic `ld`.
   - `global_load_word_if` reads as a branch.
   - `global_add_atomic_word` and `wide_mul` read longer than the ruleset's.
   - `wide_mul` reads `mul.lo.s` where the ruleset holds `mul.lo.u`, and folds with nothing to prove the two one word here.
   - The ruleset holds no `predicate_bitand` or `predicate_bitxor`.

   **The loop.** It is the loop, and it is the work. The query protocol above gives the loop its shape, and nothing emits one yet.
   - The cost bound is the open part of it. It can be static, written into the query as `$10ms`. Or it can be dynamic, measured against a running average.
   - The chain clock already reads a cost in the part's own time. A bound would come from that reading.
   - That clock runs inside the SASS probe, through the toolkit, and is scaffolding (the method of [the engine plan](../../../src/engine_plan.md)).
   - The loop's clock reads by an ask put through `host_entry.h`, as each other answer does.

   **The ask.** That ask is `query_put` (`src/cu/transpiler/lstar/protocol/query/query_put.{h,c}`). It takes an address and a qualifier: `QUERY_RETAINS`, `QUERY_EQUALS` or `QUERY_ADVANCES`. It returns a cost unbound, and a bit bound. It reads the cost off a clock that is itself an address.
   - `query_put_check.c` holds it to memory that the test owns. It also holds it to the host's interrupt time at a fixed address, which the ask itself finds to advance.
   - That counter steps once a clock interrupt: half a millisecond to a millisecond. An ask is far shorter. A cost read from it is a step or nothing.
   - A bound set from it judges a run of asks, and never one.

   **Asks at unknown addresses.** Asks at addresses that nothing called safe go through `query_interface_walk` (`src/cu/transpiler/lstar/protocol/query/query_interface.{h,c}`).
   - The interface runs `query_walk` in a probe, one address after another.
   - The end of the probe answers an address that ends it. The walk goes on from the next address in a fresh probe.
   - `query_interface_check.c` holds it to address 0, which ends the asker on an address fault.
   - It also holds it to the page that each Windows process shares. That page answers reads, and ends the asker on a put.
   - Of that page's first sixteen words, the walk finds two that advance, at 0x8 and 0x14. They are the interrupt time and the system time of the page's own layout.

   **The run channel finds the part's bus as firmware enumerates one.** It never finds it the way that firmware gets told. Firmware gets its enumeration space: the configuration address, and the register offsets read from a bus standard by hand. That is a scale written into the machine, and forbidden here. The channel gets no address and no offset. It finds the enumeration space by how it answers.

   `host_address_ask` (`host_entry.h`) writes two words that share no bits, and reads each back. It sorts an address into four types:
   - HOLDS gave back what it got: plain memory.
   - FIXED gave back one word whatever it got: a constant, such as an identifier.
   - LIVE gave back a word that the part decided: a register that the part drives.
   - NOTHING gave back all ones: nothing drove the line.

   A sizing register answers LIVE. Written all ones, it gives back the mask of the bits that it decodes. That is neither the memory that would hold all ones, nor the empty line that reads all ones.

   **Where the space is.** An enumeration space is a region where a FIXED identifier and a LIVE sizing register repeat at one stride. Both halves are already measured, with nothing told:
   - the type, from `host_address_ask`;
   - the stride, from `period_read` (M18), or shift agreement over the sequence of types.

   The channel samples the range coarse with the classify ask. The gate's descent steers toward where the types are no longer flat HOLDS or flat NOTHING. That is where they start to repeat a FIXED, then a LIVE. One struck record gives the stride. The channel then reads the rest one record at a time, and not one address at a time.

   The width of a decoded region reads last, from the mask that a LIVE register gives back when written all ones. The part sets the width, and no hand writes it. On that rests the part's run channel: the records found this way, with the known order, its solve and the descent over them. NVRTC, nvJitLink and the CUDA runtime leave the loop once a written form goes to a record, and its bit reads back.

   **The monolith.** Our compiler gets its check against the monolith (`src/cu/transpiler/vendor_bin_layouts/nvidia/monolith.cu`).
   - It is one program, built once by NVIDIA's compiler, with each base precept between tags.
   - Its listing is the answer key. `monolith_run` reads its costs on the part.
   - `src/cu/transpiler/vendor_bin_layouts/nvidia/scaffolding/monolith_emit.sh` holds each block against our reader, our assembler, and the word that our compiler writes it with. It writes `monolith_differences.md` whole on each run.
   - Wherever the machine file holds a form, our reader and assembler give NVIDIA's operation bits exactly.

   The gap between our compiler and NVIDIA's output is a state error that compounds layer on layer. The fix goes from the root up, each fix read off the record:
   - **Machine file.** It holds the fields that the disassembler hides:
     - the descriptor register;
     - the field that renames the operation;
     - the field whose 0 drops the operand;
     - the operand that a form holds and does not print. It keeps the bits of the form where the reader first saw it.

     `src/cu/transpiler/vendor_bin_layouts/nvidia/scaffolding/interface_sass_unprinted.sh` asks the part what each value of such a field does. It writes `interface_sass_unprinted.md` whole.
     - **Predicates left out.** The same operation can leave a predicate out of its text at PT, as a load's at bits 64 to 67. That is the run of that operand, and its form's own bits where the text drops it. The load's holds its number inverted. The part answers each printed predicate as written.
     - **Renames.** Our reader names a form that a value renames by that value. A multiplier of 0 or RZ reads IMAD.MOV, of 1 IMAD.IADD, and of any other IMAD.
     - **Branch targets.** The disassembler prints a relative branch target as the address that it lands on. The probe reads it as its distance from the instruction after it. Each branch form holds its distance at bits 34 to 81, and a predicate that it prints at 87 to 90.
     - **Hidden operands.** A bit can have a value that leaves an operand out of the text, under another name. BAR.SYNCALL is BAR.SYNC with its barrier left out. That bit is the operation's.
     - **Fields printed twice.** BAR.SYNC R0, R0 prints its one register twice. That field is both operands', and the assembler refuses two values for it.
     - All 2928 forms read back under their own operation, from their own encoding.

     **With `--forms`**, the script asks each form that holds an unprinted operand, with its operands filled by their types. It writes `interface_sass_unprinted_forms.md`.
     - Of 437 such forms, 368 get an ask. 375 of their 379 runs answer alike at each value asked.
     - Each cubin that it writes declares 255 registers a thread. A kernel refuses a register number past the count that it declares.
     - F2FP's run at 64 to 72 fails at bits 68 to 71 under the pattern's 10. It answers alike at each bit under 255.
     - The part refuses BAR.SYNC's and NANOSLEEP's runs at each turned bit.

     **Atomics.** A form that takes an address gets its ask through the word that it writes. None of the 40 atomics that hold an unprinted register at 64 to 71 runs at its own bits.
     - 22 fail as illegal instructions.
     - 18 take a 32-bit or shared address that nothing in the question backs.
     - Turned bits reached all 40.
     - NVIDIA's compiler writes an atomic for an atomic on `.global`, through a 64-bit pointer. Its 64-bit add holds the descriptor register at 64 to 69. It holds two bits at 70 and 71, no register, and refuses other values there.
     - The forms with no result to read get no ask.

     **Turns.** `imp protocol learn turns` turns bits 12 to 104 of each form, one at a time, over its turn case. It runs each on the part. `learn registers` reads which operand each run that it found carries. Both keep what the part answers in the machine file (`src/cu/transpiler/lstar/protocol/khw_learn/khw_learn.c`).
     - A turned bit goes to the part only where its operation key holds forms in the machine file.
     - None of those forms may be a control transfer or a wait.
     - Each other bit gets the mark "skipped", and runs on nothing.
   - **Scheduler bits.** NVIDIA sets them an instruction at a time.
     - A late result sits behind a write barrier, and a store behind a read barrier. The app reads them from what NVIDIA's compiler writes over the tree (`monolith_scheduler.md`).
     - The soonest read of a fixed result is the part's answer on the run channel. `pairs stall` walks it down. `sm_86.ksc` stores it as `run answers <stall> stall <writer> <reader>`.
     - Our safe word stalls each instruction by the pairs of its result (`sass_line_stall`). It begins at the most that its operation needed in any answered pair. Each later instruction that names the result needs the count of its own pair, less the cycles between the two.
     - A pair with no answer needs the longest stall. So does a branch, and so does the end of a text with no `EXIT`. Take a compare that another compare reads at 4. The part gives 13 for `ISETP.GE.U32.AND` into `EXIT`, and no count for `ISETP.LE.U32.AND` into `EXIT`. The bound test of the ruleset thus takes 15 before its exit.
     - **Built.** `assemble_check` holds the rule over an answered pair, an exit, a line between, a load and an open end, 21 checks.
     - **Read.** `pairs stall` faults the part by its design: a load reads through an address that is not back yet.
     - `sm_86.ksc` holds none until the stick answers whole at the longest stalls. That run is the baseline for the time of each stall. A stall stays at the longest whose time matches the shortest.
     - `cubin_safe` asks no stall of an instruction that a form holds. A short one gives a wrong answer, and never a kernel that does not return.
   - **Written forms searched on the part.** `imp protocol pairs writings` (`src/cu/transpiler/lstar/protocol/table/identity/identity.cu`) does the search.
     - It takes each form of the machine file that writes a register from registers, predicates and numbers alone: 745 of 2928.
     - It puts each in place of the kernel's IADD3, through the gate. It runs it on the part over 256 cases at once.
     - The cases are the ladder's two-word cases, and the words that a width turns on against the counts that a shift turns on. They also hold words drawn as `chain_build` draws its sweep.
     - A form goes with each assignment of the two words and RZ to its register sources that gives both.
     - A number whose field is eight bits wide, a truth table, goes with each of its 256 values.
     - It writes `writings.txt` into its run: 5685 cubins. 5394 run, and the part refuses 291.
     - Each precept that carries a word holds under at least one form. asr, rol and ror each hold as a `.W` funnel, given the word on both halves. Each ladder relation but same holds.
     - On the ladder's cases alone, a dot product of bytes holds product, and each shift holds up or down. The drawn words take them out.
     - Up and down hold only under `.W`. The precept wraps a count of 32 and more, and the forms without `.W` answer 0 there.
   - **Arrangements run on the part.** The same mode writes each arrangement of `sm_86.kdm`, node by node. Each node is the first form that the search found for its precept.
     - It runs all 3068 over the same cases, and writes `chains.txt` into its run.
     - Each one answers its relation on each case: add 1202, take 1047, up 411 and down 408.
     - Then `gate_descent` places one or two cases for each relation. They go to each arrangement that it descends over, 3575 of them, on the part alone.
     - `descent.txt` holds the part's verdicts beside the descent's. What is on the part is on the host for each relation, and no verdict differs.
   - **`sass.krs`.**
     - `word_shl` and `word_shr` carry no `.W`. A count of 32 or more answers 0, where the precept wraps it.
     - The machine file holds no `.W` form with a number for the count. The code generator writes number counts of 1 to 31 alone, where both forms agree.
     - `word_funnel_right` carries no `.W`, and has no left form.
     - There is no arithmetic shift form.
     - NOT, NAND and NOR have no form. Each is one `LOP3` (0x33, 0x3f, 0x03).
     - Add and subtract write `IADD3` alone.
   - **Word web and alphabet web.** On this part, each gate is one `LOP3` node. ASR, ROL and ROR are each one `SHF` node.
     - The webs hold gates as separate precepts, with NOT and NAND written from each other.
     - The webs hold the rotates and the sign spread as trees that the width counts.
     - `word_shl` and `word_shr` are the precept by the word web, and not by its form.
   - **Candidates for the part's clock to choose between:**
     - ERR, as a trap in place or a branch to a handler;
     - MOV, as the passage or `word_copy`;
     - ADD and SUB, as `IADD3` or `IMAD.IADD`;
     - MUL, as `IMUL` or `IMAD`.
   - **Past the monolith:** NAND and NOR in one `LOP3`, where NVIDIA writes two. ROL and ROR in one `SHF`, without the guard that NVIDIA keeps from the source.
   - The harness walks the alphabet tree one level where a precept has no word.

2. **`.kdm` costs count nodes.** `utils/maint/engine/chain_check.sh` writes 2857 arrangements over 27.6M tried. That is add 1140, take 904, up 409, down 404, each once. It writes nothing for same, places or product at three nodes.
   - `imp protocol pairs cost` takes each one whose nodes are words that `sass.krs` writes. It puts it at a link of its operator's word, in a chain of ours, and holds it to the host.
   - It reads the part's clock over it, with each question in one round. All 2857 get a cost, each alike with the host, at 4 clocks a node.
   - `word_nand`, `word_nor`, `word_rol` and `word_ror` come from the forms that the part answers for each precept (`writings.txt` of `imp protocol pairs writings`).
   - The stall walk reads each rotate's soonest in the arrangements that hold it.
   - The safe word stalls each link by its writer's soonest at the least, whether the next link reads it or not. Each operation that the arrangements use reads soonest at 4. Thus a cost counts nodes.
   - Only a word that stalls where a link reads the one before it can tell apart arrangements of one count of nodes.

3. **The query record holds its asks and their costs, and not yet the paths over them.** `.kqr`, the query record, holds the asks put to a member and the paths read off them, in that order.
   - First comes each probe and what came back. It marks each cost, refusal and censored sample.
   - Then comes the best path per problem, over those same asks.

   It takes the stem that the rest of the set takes. That face, `.kdm` and `.knf` under one stem are a member's coherence map. Together they fingerprint it exactly. It carries the general and specific split that `.kdm` carries:
   - a generic block, good for any member of a class;
   - a specific block, with the best combination available for one section of one member.

   Keep the asks beside the paths, and the fingerprint stays independent of `.kdm`, not a cache of it. A refused or censored probe appears nowhere in a table of chain costs. Yet it separates two parts that cost the same.

   **What the record holds now.** Each mode of `imp protocol pairs` writes `sm_86.kqr` beside R. `kqr_record/` in `includes/file_defs/kqr` reads and writes it.
   - Each untimed ask and what came back: each case's word, or the refusal.
   - The mark timed_out, where the watchdog ended it.
   - The mark censored, where the gate withheld it from the part to protect the whole.
   - Each timed ask, a sample of its own, with the nanoseconds that its launches took.
   - Then each pair and its verdict.

   **How a cycle uses it.** A cycle reads it first, and asks the part only what no cycle asked.
   - A timed ask is the exception, and goes each time.
   - An ask that timed out goes again, until an answer resolves it.
   - An open pair is the question that a further pass takes up.
   - The curve of task 1006 writes 293 samples: 278 with their cost, and 15 refused.
   - The asks and samples are in the order of their puts.
   - Before them stands each cycle that put a new one, with its mode, its seed where it draws one, and its rounds.
   - A cycle that the record answers whole writes no line.

   Nothing writes the best path over chain costs, or the general and specific split, yet.

4. **The order of asks exists on the host, and nothing emits it to a target.** The host proves the order, its solve and the contention read (M24 in the engine table, Q5, Q7).
   - The device half is open. It is a container that runs a chain's covered links, and reads the part's clock around them.
   - It goes through the channel in Open 1, with the censored-sample mark and the reference ask beside it.
   - Its answer carries one bit a check, 128 an ask, and never one bit over a set (Q15).
   - The costs of the part's forms wait on this half. The cost that the protocol names is the advance of the word on the bus across the ask (Q1).
   - Each cost in cycles read on the part so far is a clock read by hand. That is the `SR_CLOCKLO` of the monolith, of the identity and of the costs pass. The timer register and the stamps read a launch in nanoseconds, and not a form in cycles (P6, measured).

5. **Stem membership has a written rule, and nothing reads it.** A set rests on two members that share a stem. Pairwise agreement inside a floor cannot decide it.

   `src/cu/transpiler/lstar/protocol/order/stem_group.{h,c}` holds an anchored group rule:
   - the members go in an order fixed by what they are, the finest floor first;
   - the first member with no group anchors one;
   - each member with no group that agrees with that anchor joins it.

   Agreement is a conjunction over rows at the coarser floor. A row that one member refused and the other measured separates them.

   `stem_group_check.c` holds it, and `utils/maint/engine/chain_check.sh` runs it.
   - `order_check.py` breaks pairwise agreement with three members. They group the same way in all six orders.
   - Over 400 drawn sets, each member agrees with its anchor, and no two anchors agree.
   - Each set groups alike under 24 shuffles.

   A group is a function of the whole set. A block written for one gets a new write when the set changes. The open part is the general block in `.kdm`, keyed to a group, which nothing writes yet.

6. **The code generator reads the part's ruleset with its open forms.** It reads a ruleset whole (`ruleset_core_read.h`):
   - a bank of each of the nine that its schema names (`machine_ir_types.h`);
   - each of its fourteen fixed registers, a toolchain and a header, each given;
   - each of its 165 forms: given, `nop`, `err` or open.

   A form that no entry gives is open (P10). The reader refuses a lane that decides an open form, as it refuses one that decides an `err`. The question goes to nothing, and nothing gets written with a hole in it.

   `orior_krs_write` writes `sass.krs` and `sm_86.krs` from what the part answered alone, a form for each word answered. The banks, the fixed registers, the toolchain and the header stay as given, until item 1 and Open 6.2 replace them.

   **Measured** on the tree's files (`ruleset_read_test`): `sass.krs` reads with 10 forms given and 155 open. A lane through `program_note` fails, and one through `word_add` gets its write.

   Each is a fact of the part, and goes to the part as an ask (P11, P14). Each round goes dry through the airlock first, then gets a cross-check against the vendor's disassembler, then goes out:
   1. The banks, by P11's Step 1 and Step 9:
      - the width;
      - the last register, R252, walked already;
      - the predicates, walked the same way;
      - a wide value read back from an even pair of registers;
      - a store and a load through the lane's address, read back;
      - the widest number that a form's number field holds.

      Each bank takes the cheapest place where the part answers that it holds (P6).
   2. The fixed registers. One is the register that reads 0 whatever you write to it. Others are the lane's number, the record and the index. They sit where the kernel that the system accepted holds each at its position. The banks' asks place the ten others.

      **Measured** on sm_86 (`imp protocol pairs fixed`). `sm_86.ksc` keeps the answers:
      - `run answers 00000010 probe place`: the position at place 16 of the kernel's 32;
      - `run answers 000000ff fixed zero`: zero is RZ;
      - `run answers 00000004 fixed record`: the record in R4;
      - `run answers 00000002 fixed index`: the index in R2;
      - `run answers 00000000 case word 0` and `run answers 00000007 case word 1`: the case's words left in R0 and R7.

      No register holds the lane's number at the position.
   3. The toolchain and the header. One is a container that the vendor's writer makes, loaded and returned from. The other is the least opening that a kernel runs with.

      **Measured** on sm_86 (`imp protocol pairs frame`). `sm_86.ksc` keeps `run answers 00000001 container returned` and `run answers 00000001 opening least`. The container returned over 648 cases. The least opening begins at place 1 of the kernel's 32.
   4. Each form that the schema names. P11's Steps 2 to 7 ask it where the ladder holds its relation. A walk of its own asks it where the ladder holds none, as P7 asks `loop_back_if`.

      **Measured** on sm_86, the frame's forms (Open 6.4):
      - `thread_idx_x`, `block_idx_x`, `block_dim_x`, `word_set`, `global_load_constant_word`, `record_store_word`, `return` and `exit_if` are in `sm_86.krs`, beside `word_add`;
      - `word_sub`, `word_mul`, `word_shl` and `word_shr` sit beside them, from the seeded forms;
      - from Step 6's comparison: `test_word_ne`, `test_word_lt`, `test_word_le`, `test_word_gt`, `test_word_ge` and the signed four;
      - `test_word_eq` is not written yet.

      `parameter_load_word` waits on the parameters' base, and the offset's unit, asked of the part.
   5. `orior_krs_write` writes each answer. The code generator reads the part's ruleset whole. The bridge's pairs go out: dry, then crossed against the vendor's disassembler, then on the part.
   6. Each instrument that writes a chain of ours reads the part's ruleset. It writes the chains whose forms the ruleset gives. It does not write a chain that decides an open form.

      **The lane's structure is written `nop`.** The schema gives each of its forms a type (`schema_forms.h`):
      - an operation;
      - a form with a relation of its own: the ladder's, the frame's, the host's questions', or a walk of its own;
      - the lane's structure.

      The lane's structure is the 34 forms that the word web names as the kernel that a lane goes into. That is the notes, the declarations, the lane's and the kernel's opening and close, and the launch's and the shared memory's. It is also the states, the asks, `cast_global` and the unit.
      - A structure form names no operation, and has no tree.
      - A position whose relation holds of nothing has each form, and the empty text, as survivors.
      - P6 keeps the cheapest, the empty text. `orior_krs_write` writes it as `nop`, with the parameters that `cu.krs` names.
      - On the part, the kernel that the system accepted is the lane's frame (Open 6.3). Nothing is where a C ruleset writes a declaration.

      **Measured** on the tree's files: `sm_86.krs` holds 10 forms and 34 `nop` lines.
      - A lane through `program_note` gets its write. One through `word_div`, open, fails.
      - The stick's engine writes `kernel_open` into each of its 1016 kernels. It goes on to the kernel's own places, which are item 4's next cut.

      **Measured**, the course (`imp protocol course --leave all`). It runs to `pairs past` and stops there, since the walk has no chain of ours. Each of the stick's 1016 kernels stops at `blockDim.x`.

## The run, a database (Q20)

**A run is one table of blobs. The plan makes it a database of its own, with a table for each area of it.** A run's `.qry` holds each blob passed to it, and a table of them, a row a blob (`qry.h`). A row holds its name's hash, its sequence, its time, its priority, and where its bytes sit.
- Each process of the run passes into a ring of its own. The writer moves each ring into the run in turn.
- A file passed to the run goes to its place once the run ends (`qry_filed`). While the run runs, each file reads from memory (`qry_file_read`).
- A `.kqr` that a run keeps is a view of the run's table of asks, a row each record (`kqr_tabled_by`).

The run as planned:

- **A table for each area.** Each of these owns a table:
  - the teacher's asks, the carrier's launches, and the gate's verdicts;
  - the overseer's conferences and lessons, and the cross's pairs;
  - the writers' files, and each trace.

  A row holds fixed numbers:
  - its key, the run's sequence;
  - its who (`QryWho`): the source, the line, the program and the time;
  - the columns that its table names, each a number.

  A text goes once into the run's table of texts. A row names it by its number, as a `.kqr` names its texts (`krep_records.h`). A table's columns and codes are in its oracle, `<area>.oracle.tsv`. Its reader and the decoder read them from there.
- **The tables.** Past the key and the who, each row holds these columns. Each is a number. A text goes by its number. Bytes of a length that a row cannot fix go by the key of their blob:
  - texts: the text's bytes, each text once for each process that numbers it.
  - blobs: the blob's name, its bytes and its priority, as the `.qry`'s table holds them (`qry.h`).
  - links: the key that a link is from, the key that it is to, and the link's code. That is each relation between rows that one column cannot hold. It covers the launches that a verdict read, the accounts that a conference heard, and the rows that a file came from.
  - asks, the teacher's: the records that `.kqr` holds, a row each (`kqr.h`).
    - An ask: its identity, the hash of its code, and its registers, threads, blocks and launches. Then its count of cases and the hash of its cases. Then its answer's code, the blob of its words, and the text of its refusal.
    - A sample: its identity, its answer's code, its nanoseconds, and the least and the most that one launch took.
    - A cycle, a seed and a round: each its number.
    - A pair: its two forms' texts, the hash of what its put reads, and its verdict's text.
  - launches, the carrier's: the ask's key, and the blobs of its code and its container. Then the outcome's code: answered, refused, timed out or faulted. Then its nanoseconds, the least and the most that one launch took, and the text of what the carrier said.
  - verdicts, the gate's: the ask's key, the rule's number, withheld or put, and the text of its reason.
  - accounts, conferences and lessons, the overseer's:
    - an account: the expert's code, and the text that it gave;
    - a conference: the question's key, the cause's code, and its ruling's code, consensus or none. The accounts that it heard are its links.
    - a lesson: the conference's key, the cause's code, the text of its carrier or each carrier, and the text of the stand-in as written.
  - pairs, the cross's: the texts of its two forms, and the verdict's code, closed or open. Then its count of cases alike, and the key of the case that closed it.
  - files, the writers': the text of its path, and the blob of its bytes. The rows that it came from are its links.
- **A trace is rows.** Each row carries its who: the source and the line of the code that made it. An area's trace is its rows in the order of their keys. A decision can make no row of its own, such as an ask that the gate puts past a rule. That decision is a row of its area's table, with the decision's code.
- **A buffer for each member.** Each process of a run is a member. It passes its ordinary blobs into a ring of its own in the run's shared memory, at the ring's tail (`qry_member.h`). No other member takes a lock on it.
  - The writer takes the members in turn. On a member's turn, it moves all from the ring's head to its tail into the run's buffer, in one go. Each blob gets its sequence as it goes in.
  - The turn of a ring that holds nothing does nothing. The member keeps on, past what the writer takes.
  - A panic and a critical blob go in at the tail as they pass, ahead of each member.
  - A process moves its own ring before another reads what it passed (`qry_moved`). It settles each ring once a process that it started ends (`qry_settled`).

  **The CRC.** The member that passes a blob computes its CRC-64/XZ as it passes it.
  - The ring blob's head carries the CRC. One copy writes it with the rest of the head, before the tail goes public. Thus nothing gets in after the fact.
  - The writer holds the bytes to it as it moves them. It steps over a blob that does not hold, and counts it in its account.
  - The row carries the CRC from there to the finished file's table. That table's dump copies the rows, and passes over no blob's bytes again.
  - In all, two passes go over a blob's bytes: the member's and the writer's.
- **One writer.** The pressure buffer drains each area's buffer into the `.qry`, as it writes blobs. Panics go first, then critical, then the ordinary rows in stretches. As the run ends, it dumps each table's rows and its index beside the blobs. The blobs stay a table of their own for raw bytes, such as a cubin or a listing.
- **Readers read the run where the writer writes it.** A module passes its blobs to its own buffer: a ring, with each blob's CRC.
  - The writer takes each module's ring in its turn, the one schedule of a run. It places each blob in the run's database in that order.
  - A reader reads the run where the writer writes it, the buffer in shared memory, from where its last read stopped (`qry_read`). Nothing orders it again.
  - The writer says nothing of a blob that it places, and no event carries one.
  - The protocol panel reads the run this way, in the order that the writer placed them. That includes the disassembler's readings, the carrier's launches, the gate's verdicts, the conferences and the teacher's rounds.
- **The plan.** A pass of the teacher passes `plan.txt` as it starts: the count of questions that it will put.
  - The turns pass counts the forms' bits.
  - The register pass counts the runs' settings over the stages.
  - The costs pass counts the forms timed.

  The panel lays the pass out as a line of nodes before it runs, one a round, from that count. A costs pass is one form a round. Each other pass is 8192 questions a round. The fire walks the line as the rounds go out and come back.
- **The panel.** The protocol is one job of the app: the course. `imp protocol course [--from <step>] [--leave all|none]` runs the passes in order, each a run of its own:
  - vendor tables, discover, turns, registers, write krs;
  - stick engine, pairs stick, pairs past, costs, write krs.

  It says each step on its console as it begins, `course: step <k> of <n>: <name>`. It says where it stops, and that it ended.

  The app's protocol panel (`ui/README.md`, the protocol panel) shows the course as one line.
  - A circle for each step holds its name, with the fuse between them.
  - The fuse is burnt behind the step under way, and afire at it. The fire is part way to the next, by how far the step's own pass got.
  - A step where the course stopped shows in the error's color.
  - Under the line sits one line of words: the step and its round, the time gone, and the errors where there are any.
  - The console is a second tab.

  A pass run alone from the command line shows its own line the same way: Tools, Run, Carried in, Plan, its rounds, Written and Leave. A plan of more than twelve rounds shows one stretch of it.
  - The strip's Protocol button opens the job.
  - The Protocol menu holds the one entry.
  - The Run view lists the protocol once.
  - The window launches a pass, and the window shows it.
- **Rows keyed to rows.** A row names the rows that it follows from by their keys:
  - a launch names the ask that it carried;
  - a verdict names the launches that it read;
  - a conference names the refusals that it heard;
  - a file names the rows that it came from.

  A question about a run is a walk over keys. The decoder (`orior_kdecode`) is its select: a table, a range of keys, raw or decoded.
- **Files as views.** Nothing writes a file in its place while the run runs.
  - A file passed to the run is a row of the files table, with its bytes. Each program of the run reads the latest of it from the run (`qry_file_read`).
  - The writer writes each file in its place as the run ends.
  - A file that the run reads from the disk goes into the run on its first read. Later reads come from memory. While the run runs, it reads from memory, and not the disk.
  - A tool outside the run can read a file from the disk while the run runs: nvcc, nvdisasm, or a script's `cmp`. It gets a stream that the run puts out for it (`qry_streamed`), as `measuring_stick_query.c` points nvdisasm.

The build goes in this order. The checks that hold the run now verify each step (`chain_check.sh`, the overseer's check, the writers' bytes):

1. A buffer for each member, under the blob calls as they are. The time of a hand, measured under contention, before and after.
   - **Built and measured** (`build/harness/qry/hand_time.sh`): 2000 passes of 256 bytes, or 200 of 64 KiB, a process.
   - A hand of 256 bytes takes a median of 0.1 µs at 1, 4 and 16 processes. Under the one lock it took 1.2 to 1.4 µs.
   - Its 99th hundredth is 1.4 to 2.3 µs, against 5.5 to 18.
   - A hand of 64 KiB takes a median of 31 to 41 µs, against 30 to 50. Its 99th hundredth is 170 to 2491 µs, against 56 to 341.
   - 16 processes hand theirs in 15.4 ms, against 25.0.
   - Each byte reaches the run as passed.
2. Files written as the run ends. The build finds each step that reads a filed file from the disk while the run runs. It points each at a stream.
   - **Built.** The writer writes each file's latest passed bytes in its place. It does so once it dumps the `.qry`, and before it says that it stopped.
   - A file that the run reads from the disk goes into the run, and reads from memory after.
   - The engine's ruleset reader reads each ruleset, `.kdm` and `.ksc` as the run holds it. A program built without the run's buffer links to stand-ins that read the disk (`ruleset_flat/`).
   - Each other read of a file that the run writes goes through the run. That is `orior_klq_identity`'s pipe rows, the descent's cases, and `sass.krs` in the scaffolding and the monolith.
   - `kdm_check` holds that, while the run runs, a file that the run writes reads from the run and not the disk. `chain_check.sh` holds it in its place once the run ends.
3. Rows. The head and the records of `krep_records.h` become a table of the run. The teacher's asks come first, which `.kqr` holds. `.kqr` then becomes a view of that table.
   - **Built.** A k-file that a run will write is a view of a table of the run (`krep_tabled_by`).
   - Its head is a critical row, whose sequence is the file's key.
   - Then comes a row of each text and each record that it holds.
   - Then comes a row of each text that it takes, and each record put, given other words, or let go after. Each record has its row of the who in force over it.
   - The file written is the file that its rows put together, in the order that the run holds them (`krep_viewed`). Its rows and their numbers are in `krep_records.oracle.tsv`.
   - The teacher's R, and `orior_klq_identity`'s record, are each a view of the table of asks (`kqr_tabled_by`). A text is a row of the file's table, as the file numbers it.
   - `kqr_check` holds that the rows put together the record as stored, each text and each record. It does so on its own record, before and after what a run puts, and on the part's three records.
   - The largest, 15023 records, becomes a view in 77 ms, and goes back together in 142 ms. The tracked one takes 6.4 ms and 2.5 ms (`build/harness/kqr/table_time.sh`).
4. The carrier's launches, the gate's verdicts, the overseer, the cross and the writers, a table each. Also the table of texts that each table names its texts from.
   - One call passes a row of these (`table_text.h`). It passes a blob of the table's name, the who's two words, then the table's columns. Each column is a 64-bit word, in the order that the table's oracle gives (`<table>.oracle.tsv` beside `table_text.h`).
   - A text's number is the 64-bit FNV-1a hash of its bytes. Each process passes a text to the table of texts the first time that it numbers it. Thus a text that two processes number is in the table once for each, under one number.
   - An ask's key is the sequence of its code's blob, `question<n>.bin`. The teacher passes it, and the carrier reads it before it puts the question.

   In this order:
   1. The rows and the table of texts, and the carrier's launches and the gate's verdicts (`cubin_run.c`).
      - A launch row for each launch that the carrier makes. It holds its ask's key, and its outcome's code: answered, refused, faulted or timed out. It also holds its count of timed launches and its nanoseconds. Then come the least and the most that one launch took, and the text of what the carrier said.
      - A verdict row for each question that the gate reads, put or withheld. It holds its ask's key, the rule's number, withheld or put, the byte that it stopped at, and the text of its reason.

      **Built.** `table_text.h` passes a row and numbers a text. `qry_rows_check` holds a row to its who and its columns as passed. It holds a text to its number, and its one row a process.
      - The carrier passes a verdict row for each question that its gate reads. That is the airlock's pop, with the part taken out and the carrier live.
      - It passes a launch row for each launch. The tables' columns and codes are in `verdicts.oracle.tsv`, `launches.oracle.tsv` and `texts.oracle.tsv`.
      - The overseer's check uses the real carrier and cross. It holds that each verdict row of the pop has the key of its ask.
      - A row is "withheld" where a rule broke, and its reason is a text of the table of texts.
      - An ask read again, with the count that clears it, makes a second row of it.
      - A launch row goes in only where a launch reaches the part, and none did yet.
   2. The overseer's accounts, conferences and lessons (`overseer.c`). **Built:**
      - each account that the overseer hears is a row of the run's accounts: its expert's text, its own text, and the cause that it reads;
      - each conference that it holds is a row of its conferences: its ruling, the accounts that it heard, the lesson where it taught one, and its words;
      - each lesson that it teaches is a row of its lessons: its cause, its carrier, and the stand-in as written.

      The oracles are `accounts.oracle.tsv`, `conferences.oracle.tsv` and `lessons.oracle.tsv`. The overseer knows a question by its identity, and not by its code's blob. Each row names its conference by the identity's number in the table of texts. The overseer's check holds a conference's row, each of its seven accounts' rows, and its lesson's row to its ruling.
   3. The cross's pairs (`klq_identity.cu`), the writers' files (`qry_filed_by`), and the links between rows. **Built:**
      - Each pair that the pair mode keeps is a row of the run's pairs (`pairs.oracle.tsv`). It holds its two forms' texts, closed or open, and its count of cases alike. It also holds the case that closed it, the hash of what its put reads, and its verdict's text.
      - Each file written is a row of the run's files (`files.oracle.tsv`). It goes critical after its bytes, in place of the blob that followed them. It holds its who, its bytes' blob and its path.
      - A k-file written as a view of its table has its bytes' blob linked to the head row of its rows (`links.oracle.tsv`). No other link so far lies outside what a column of a row can hold.

      `who_check` holds a file's row to its who, its sequence and its path. `kqr_check` holds the link. No pair row exists yet: the pair mode did not run since.
5. `orior_kdecode` reads the tables. **Built:** `orior_kdecode --table <table> <run.qry>` reads each blob of the run in the order of their sequences (`qry_file_each`). It gives the rows of the table from `--from` through `--to`, `--count` of them at most.
   - Raw: a line of each row's key, and its words in hex.
   - Decoded: a line of its key, the row's type, and each column as its oracle gives it. A key comes with its blob's name. A text comes by its number and its bytes. A code comes by its name in the oracle, or in the oracle that its gloss names. The who comes named.

   **Texts and k-files.** The table of texts comes as its texts. A table with no oracle is a k-file's, where the run holds its head. Each row is its change, as `krep_records.oracle.tsv` names it. A record put goes named through its format's oracle. Where the run holds no head, the table comes raw.

   **Oracles in the run.** As the run ends, the writer puts into it the oracle of each table that it holds (`qry_write_until_stopped`). It reads it from the tree, where the run holds none of the oracle's name:
   - for a table of the run's own, its `<table>.oracle.tsv` beside `table_text.h`;
   - for a k-file's table, `krep_records.oracle.tsv` and its type's oracle.

   An oracle that a program of the run passed as a current file is in the run, and goes to its place. `orior_kdecode` reads an oracle as the run holds it, the latest blob of its name. Where the run holds none, it reads it from the tree.

   `kdecode_check.sh` runs from `chain_check.sh`, on the run that the checks of R, the who and the rows wrote. It holds the select to what the run holds. It decodes the run through its own oracles, with no tree to read one from (12 checks).
6. The plan blob of the teacher's passes, and the app's protocol panel (`ui/README.md`, the protocol panel). The panel reads a live run through `qry_read`, from where its last read stopped.
   - **Built**: the plan and the panel.
   - **Measured** dry: a register pass passes `registers 7872`, and the panel's reading holds in the app's harness.
   - **Theory**: the panel reads the run through `qry_read` alone. Now the window reads a line that the writer prints for each blob. The run's design has no place for that line.

## The query

**The run's lifecycle and each loop of the protocol are one C module, `ui/query/src`.** The writer, the carrier, the cross and the teacher are C programs of their own.
- The run is a database of processes.
- A carrier's fault takes its process alone.
- One writer owns the buffer.

The query starts, joins, carries into, reads, leaves, stops and keeps a run. It builds each program where its sources are newer. It holds the order that each loop runs its programs in, with the words that it gives them.

**Where it lives.** `ui/cli/build.sh` compiles `ui/query/src` into `imp`, the command line, beside `ui/cli/src`. `query.h` is its face. `query_jobs.c` (`ui/cli/src/runs`) reads its command list.
- The query gives a plain list of its commands. Each has its id, title, what it is for, its params, and the words that run it (`commands_list.c`).
- The catalog makes a job of each, in the protocol group. The job's one step runs `imp` itself with those words.
- The window runs and streams that job as it runs any job.
- The terminal runs the same code, in its own process (`imp protocol <command> <words>`).

**The files.** Each holds one thing:

| file | holds |
|---|---|
| `query.h` | the face: the roles, the sink, the leave choice, the prompter, the command list and `query_run` |
| `query_commands.c` | the dispatch: words in, lines out through a sink, the code back. Each loop runs under a context: the tree, the programs, the sink and the `--leave` choice |
| `commands_list.c` | the commands, the one list that the command line and the window read, each with its params and words; the dispatch of a command's name to its loop |
| `query_loops.h`, `query_internal.h` | what the loops and the files share |
| `query_calls.c` | the query's calls of the system that the platform makes, under the query's own argument records |
| `runs/query_run.c` | a query run: its folder, its `.qry`, its writer's process, whether it joined, and the files that it read and may leave |
| `runs/writer.c`, `runs/writer_records.c` | the run's writer from this process, and the run's records read |
| `runs/run_folder.c` | a folder's runs, each numbered newest first; the next one's name with the clock's stamp; a run read back out of its crystal |
| `runs/leaves.c` | what a run leaves, compared with the tree, shown and confirmed before the writer writes it in place |
| `runs/query_write.c` | the writers over the part's files and the rulesets; the query: the bridge written over two languages' rulesets, then its pairs put to a part |
| `runs/retention.c`, `runs/retention_part.c` | the keepers: the writers' accounts of each run, crystals where the part is free, the newest runs kept |
| `runs/sweep.c` | the host swept; `platform_host.h` and `files_host.js` written from the sweeps' median |
| `tools/tools.c` | each C program that a loop runs, a row each: its sources, its includes, its language and flags, how it links, and the folders whose headers make it stale. A stale tool is built into `build/engine/<name>`, the compilers all at once, and the stamp of the last link |
| `tools/query_programs.c` | the programs, named by role and never by path |
| `learn/learn.c`, `learn/learn_steps.c`, `learn/learn_files.c` | the part passes: discover, seed, turns, registers, costs, stale, late, branch, reach, clock, rounds, dry and enumerate |
| `learn/course.c` | the course: the whole protocol as one job and one run |
| `learn/cross.c` | the cross alone, over the latest listed questions, carried into a run of its own; it reaches no part |
| `learn/pairs.c`, `learn/pairs_modes.c`, `learn/pairs_judged.c` | the bridge's pairs put to the part, and the other modes of `orior_klq_identity` |
| `learn/stick.c` | the vendor's reading of the stick, and the engine's stick checked against it |
| `learn/tables.c`, `learn/tables_pull.c` | the vendor's tables, pulled off its disassembler, and their two readings |
| `learn/decode.c` | a run's tables and blobs, read through the decoder |

**The programs it needs.** The query names a program by its role, and never by a path (`QueryPrograms`). The roles are the C compiler, the C++ compiler, `nvcc` with `nvdisasm` and `cuobjdump` beside it, `cl` for nvcc's host on Windows, Python, `nvidia-smi`, `docker`, `curl` and `tar`.
- The command line gives each role over its toolchains (`query_jobs.c`): the one chosen under File, Toolchains.
- Where the reader chose no toolchain, it falls back to the PATH alone (`query_on_path`).
- A program that it cannot find stops the loop that needs it, before the loop starts. The message names the tool. It says that File, Toolchains opens its install page, or takes its folder.
- The query finds the vendor's programs, and never builds them.

**The tools.** `tools.c` holds a row for each tool: `orior_qry_writer`, `orior_cubin_run`, `orior_cubin_listing`, `orior_bus_clock`, `orior_measuring_stick_query`, `orior_khw_learn`, `orior_khw_machine_write` and `orior_sass_listing_seeds`. It also holds `orior_krs_write`, `orior_gsm_write`, `orior_klq_write`, `orior_klq_decoder`, `orior_klq_identity`, `orior_kdecode`, `orior_measuring_stick_read`, `orior_measuring_stick_engine`, `orior_tables_funnel` and `orior_tables_read`.
- Each row has its sources, includes and flags.
- `s_query_file_defs` lists, in one place, the file definitions that each of them links: `qry`, `krep_records`, `kfile_lines`, `kqr_record`, `ksc`, `kdm` and `krf`.
- `file_defs.sh` and `qry_run.sh` stay for the scripts that source them: the scaffolding's and the checks'. They are no loop of the query.

**The run.** `query_context_start` joins the run where `QRY` names a `.qry` whose writer runs. Else it makes `query<n>-<datetime>.qry` in the folder, with `n` one past the highest there.
- It starts `orior_qry_writer start` in the background, and waits for `ready`.
- It opens the run's buffer in the loop's own process. That process is a member of the run from then on (`qry_member.h`).
- A blob passed is one write into the process's own ring, which puts the process on the writer's turn. A read takes a blob where it sits in the buffer. No process stands between the loop and the writer.

Each line that a loop says of its own goes to the sink, and to the run as `<loop>.console`. Each program that a loop starts gets `QRY` and `QRY_TOP`, with the rest of its environment as it was.
- A carry takes each run of the folder newest first, and carries the names that it still lacks. It then passes any name that no run holds from the disk, where the file is there.
- A read passes each path under its path, from the top of the tree.
- A tee pipes the program's standard output and error into `orior_qry_writer tee <name>`. That writes each piece to the loop's output, and passes it to the run as `<name>.console` as it comes. The loop buffers nothing of the program's output.
- A pass runs a program for what it writes out. Its whole output goes as the one blob `name`, for the run's programs to read by that name.

The query reads a finished run's `.qry` through the same library. The end goes in order:
1. `left` for each file that the loop named;
2. the leaves, shown and confirmed;
3. `stop`, and a wait for the writer;
4. only the newest `QRY_RETAINED` runs of the folder stay, 64 where it names none.

A run that the loop started, and did not join, stops its writer however the loop ends. Where `qry_crystal` builds, the keepers store a run as its crystal, and read it back from there. `qry_crystal` keeps its build against the engine in `build/qry_crystal/engine`, through `src/build_engine.sh`, a build script, which stays.

**The loops.** Each runs its programs with the words below, in the folder below. It carries, reads and leaves what its row holds.


| command | builds | run in | carries, reads, leaves | runs |
|---|---|---|---|---|
| `tables read <arch> [--bank <size>] <low> <high>...` | `orior_tables_read` | `build/vendor/nvidia/qry` | nothing | `orior_tables_read`, teed as `orior_tables_read.console`: each encoding's class, its constant operand's bank, byte offset and bytes read, and rule 13's verdict against the bank size given |
| `tables fields <arch>` | `orior_tables_read` | `build/vendor/nvidia/qry` | nothing | `orior_tables_read`, teed as `orior_tables_read.console`: the spans of the bank and offset fields that the architecture's classes put a constant operand in, each with its count of classes |
| `decode --table <table> <run.qry>`, `decode [--latest] --blob <name> <run.qry>` | `orior_kdecode` | none | nothing | a run's table as `orior_kdecode` selects it, or a blob of the run by its name printed whole |
| `tables [<arch>...]` | `orior_tables_funnel` | `build/vendor/nvidia/qry` | the key cubins, the vendor's disassembler for Linux and the captures under `build/vendor/nvidia`; leaves the two tables of each architecture under `build/vendor/nvidia/tables` | nvcc over the key kernel for each architecture it lists, the disassembler in the harness's Ubuntu image with `tables_intercept.so` loaded before the C library, `tables_capture.sh`, and the funnel over each capture, each teed through the writer, the capture as `tables_capture.console` and the funnel as `orior_tables_funnel.console`; the step's own lines go to the run as `tables.console` as each is said |
| `course [--from <step>]` | each step's own | each step's own | each step's own; `--leave` holds for every step | the steps in order: vendor tables, discover, turns, registers, write krs, stick engine, pairs stick, pairs past, costs, write krs, and it stops at the first that does not end with 0 |
| `learn discover`, `seed`, `turns`, `registers`, `costs`, `stale`, `late`, `branch`, `reach`, each `[--base <cu>]` | the writer, the carrier, the cross, `orior_khw_learn`, `orior_khw_machine_write`; `seed` also `orior_sass_listing_seeds` | `build/engine/khw/qry` | carries `forms_work.txt`, `forms.txt`, `overseer.txt`; reads the part's `.khw`, `.ksc`, `.kqr` and `.faulted.txt` and the three tsv; passes the seeds, and the base through nvcc and cuobjdump | `orior_khw_learn` with the pass's words and the carrier's, teed as `orior_khw_learn.console` |
| `learn clock [<from> [<words>]]` | `orior_bus_clock` | `build/engine/khw/qry` | the part's .ksc | the ADVANCES qualifier at each register of the span through the BAR0 driver, the first that advances kept as `run answers <offset> clock address` (the timer register, found by asking) |
| `learn rounds <n>`, `learn dry [<n>]`, `learn enumerate <place>` | the same | the same | the same, the machine file under `build/engine/khw` for `dry` and `enumerate` | `orior_khw_learn` with the rounds; for `dry`, `-- dry`, then the vendor's writer in its `gate` mode to `sm_86_gate.khw` under the working folder, the carrier `--dry --list questions.txt` against that file, and the gate's counts read off `dry.txt` |
| `cross [--base <cu>]` | the writer, the carrier, the cross | `build/engine/khw/qry` | the latest run holding `questions.txt` carried in with every code and cases it lists; `forms_work.txt`, `forms.txt`, `gated.txt` | the carrier `--dry --full --list`, then the cross over it |
| `write bridge [<ruleset>...]` | `orior_klq_write` | `build/engine/klq/qry` | reads each ruleset and `Lstar.klq` | `orior_klq_write`, teed |
| `pairs <mode> [<words>] --part <part> --to <language> [--dry] [--seed <n>] [--trace <folder>]` | `orior_klq_identity`, the carrier, the cross; `orior_klq_decoder` after `pair`; the engine's stick for `text_identity` | the trace folder, else `build/engine/qry` | `host_answers.txt`, `overseer.txt`; the part's files with its `.faulted.txt`, the bridge, the rulesets and the stick's tsv; the `.kdm` for `cost` | every mode, traced |
| `write krs`, `write gsm` | `orior_krs_write` or `orior_gsm_write`, `orior_khw_machine_write` | `build/engine/krs/qry`, `build/engine/gsm/qry` | reads the part's files and the rulesets | the writer, teed |
| `stick`, `stick engine`, `stick read <words>` | `orior_measuring_stick_read`; the engine's stick | `build/measuring_stick/qry`, `build/measuring_stick/engine/qry` | the generator's `.cu` and tsv; nvcc only where the text changed; cuobjdump; leaves `sass.krs`, `measuring_stick.md` and `engine.tsv` | the read; the engine, its readings read back at one start of nvdisasm |
| `retention`, `sweep` | `qry_crystal` where it can be; the sweep runs in the query's own process | `build/qry_retention/qry`, `build/qry_sweep/qry` | the writers' accounts, the crystals, the runs kept and the sweep, each passed under its name | as the keepers do |
| `query --<from> --<to> [--<part>] [--dry]` | what `write bridge` and `pairs` build | theirs | theirs | `write bridge` over the two rulesets, then `pairs pair` where a part is named |


**The leaves.** What a run leaves is each file that it may write in its place. That is each path that it read, and each that the loop named as left. Before the writer stops, `orior_qry_writer current <path>` gives each as the run holds it. The query compares that with the tree's file.
- It passes over a file that is the same.
- A text file that differs, `.khw`, `.krs`, `.klq`, `.klm`, `.md` or `.tsv`, shows as a line diff.
- A record file that differs, `.kqr` or `.ksc`, shows as its byte counts before and after.

Then comes the prompt, a file at a time: `y`, `n`, `all` or `none` at the terminal. A loop's `--leave all|none|prompt` names the answer.
- With no `--leave`, it is `prompt` where the standard input is a terminal, and `all` where it is not.
- The window's job takes `all`, unless its form says `none`.
- The writer's `file` word passes a refused file back, as the tree holds it, before `stop`. Thus the one writer still writes each current file, and the tree's copy comes out the same.
- Nothing of this touches the disk from the query.

**The command line and the catalog.** `imp protocol <command> <words>` runs each command above. `query_jobs.c` takes each `protocol` word into `query_run`, with the lines to the terminal and the code as its exit. The catalog's `protocol` group comes off the query's command list:
- a job a command, with the command's params;
- its one step `imp` itself, with the words `protocol <command> ...` filled from the form.

The Protocol menu of `ui/cli/commands.json` lists each.

**Errors.** A program's exit code is the loop's.
- A program that the query cannot find gets its name in the message, and nothing starts.
- A writer that does not come ready ends the loop before any program runs.
- A loop that fails stops its writer, and keeps only the newest runs.
- A job stopped from the window ends as each job does: the whole process tree, with the writer in it. The `.qry` stays as the writer left it.
- The overseer's panics and conferences stay on the C side of the channel.

**The checks.** Each file of the query has a Unity suite that mirrors it, under `utils/test/ui/query/src`. That covers:
- a run's names and numbers, and what the keepers remove;
- the tools table, the stamp and the stale rule;
- the words of each command, and the dispatch;
- the leaves: a diff shown, and a refused file passed back;
- each loop's words, under `learn` and `runs`.

No shell script drives a loop. Each place in a source's comment, and in this table, that names a loop names its command. `build_stamp.sh` stays with the engine's build, and with the examples that source it. `file_defs.sh` and `qry_run.sh` stay with the scaffolding and the checks.

- **Built.** The query in C (`ui/query/src`), compiled into `imp`, with its suites under `utils/test/ui/query/src`.
- **Measured**, `learn turns` on sm_86: a round of 8184 questions. The airlock took 6.0 s (pop 1.0 s, cross 4.6 s), and the carrier 2.2 s. The carrier read 7342 questions in 115 readings, with 5424 distinct position encodings.
- **Deferred.** A run's name stamps universal time, where the old scripts stamped local time.

## The frame asked (Open 6.3)

**The two lines of a SASS ruleset's head are the part's answers.** `toolchain cubin_write` says what turns the text into a program that the part loads. `header container` says where the text's opening lines come from. Each goes to the part as an ask, on the run channel, through the airlock. The part's `.ksc` keeps each answer as a row. `orior_krs_write` writes the line only where the row is.

**The kernel asked.** Both asks put the kernel that the system accepted, `interface_probe` (`elf64_nvidia.tsv`, the container rows). Each question goes into that kernel. It loads the case's eight words, and holds the ladder's relation at its position. It stores its two answer words, and exits.

The kernel's places come from the vendor's writer, in its `kernel` mode (`orior_khw_machine_write`). It reads them out of the container, and passes them to the run as `kernel.txt`:
- a head of the places, the registers that a thread holds, and the place where the least opening begins;
- then one line a place.

The frame asks read that blob as the teacher does, and start from the whole kernel.

**The container.** The vendor's writer puts the kernel's own code into the container. It goes over the 648 cases, with no host value to check against it.
- An answer on each case means that the part loaded the container, ran the kernel, and returned. That writes `run answers 00000001 container returned`.
- The app keeps the answers as the kernel's own.
- Refused, nothing or withheld writes nothing, and the toolchain stays with no answer.

**The least opening.** The kernel's places before its close are its opening. A variant drops the kernel's first k places, and puts the rest. A check holds it against the whole kernel's own answers, case by case.
- A drop of fewer always holds: holds(k) ⇒ holds(j) for each j < k.
- The walk reads the greatest k that still answers each case as the whole kernel does. It uses Step 9's halves, between 0 and the kernel's count of places.
- A variant that the part refuses, that answers apart, or that the gate withholds counts as false.
- The answer is `run answers <k> opening least`: the place where the least opening begins. It is 0 where each place is necessary.
- Each variant and its verdict is a line of the run's blob `frame.txt`.

**Where.** It is one mode of `orior_klq_identity`, `frame` (`identity/frame.cu`).
- It runs first in the pair run's opening, before the register walk. Each row gets its write, and its record closes, before the next.
- It also runs on its own as `imp protocol pairs frame`.
- The query's pairs loop runs the vendor writer's `kernel` mode into the run before `orior_klq_identity`.
- Each ask goes into R, as each mode's does.

**What reads the rows.**

- `orior_krs_write` writes `toolchain cubin_write` where `container returned` is, and `header container` where `opening least` is. It leaves a line out where its row is not there. It says which fact the part did not answer yet. The reader refuses a ruleset without the two. `sass.krs` comes from a live run's rows, and goes in the same commit as them.
- The vendor writer's `kernel` mode passes each place. It names the place that `opening least` gives, where the part's `.ksc` beside the machine file holds the row. Where it does not, it names 0.
  - The teacher keeps the places from there. Each question that it puts after is as lean as the part allows.
  - The gate reads the places that it passes.
  - The frame asks themselves start from the whole kernel.
- The engine's SASS writing takes the opening a listing carries, the one the vendor writer passes.

**The checks.** `frame_check` sits beside the protocol's checks. `chain_check.sh` builds and runs it. It covers:
- the walk over a counted `holds`;
- the two rows written, and read back as `orior_krs_write` reads them;
- `orior_krs_write`'s head from a `.ksc` with both rows, with one, and with none;
- the kernel passed from k.

Dry: `imp protocol pairs frame --dry` goes through the airlock, and exits 0 with its dry record. `pairs pair --dry` still exits 0, with frame in its opening. Live on sm_86: the two rows are in `sm_86.ksc`. `imp protocol write krs` writes `sass.krs` from them. Both went in a commit.

- **Built.** `frame_check`, 18 checks, under `chain_check.sh`. The frame mode runs first in the pair run, and as `imp protocol pairs frame`.
- **Measured** on sm_86, over 6 asks. The container returned over 648 cases. The least opening begins at place 1 of the kernel's 32. The place before it is a load that the kernel never reads.

- **Deferred.** A frame run put dry after a live one gets each answer from R, and reports the live reading. That is the record's own rule. `sass.krs` came out byte for byte the same from the rows as it was with the hand lines. `ksc_check` fails on the tree's `sm_86.ksc`, and the CLI's bridge reading test fails on the tree's `sass.krs`. Both still stand.

## The fixed registers asked (Open 6.2)

**Four of the fourteen fixed registers are what the kernel that the system accepted leaves at its position. Each is the part's answer.**
- `zero`: the register that reads 0, whatever you write to it.
- `lane_number`: the lane's number.
- `record`: the address where the lane's answer goes.
- `index`: the address that its case's words come from.

The frame never sets the ten others, and no row names them: `carry`, `body`, `bodies`, `tables`, `threads`, `sign_base`, `indexed`, `one`, `ok` and `launch`. The banks' asks place each.

**The position.** Each place after the start of the opening goes out with the encoding that the kernel's unreached places hold.
- The position is the place whose kernel then answers the case's second word on each case. Nothing wrote the register that the kernel stores. The row is `run answers <s> probe place`.
- The vendor's writer names the position in the kernel listing's header from that row, as it names the opening.
- The teacher's first round takes it from there. It puts the places only where no row is.
- A place put with the unreached encoding runs the kernel without that place. A place that the addresses depend on faults the part.

**Zero.** The position's own instruction goes out with a write to the top of the register field. That place alone changes.
- The kernel's own closing stores read that register, and read it back in the record's second word.
- The register that the kernel stores then stays as the position found it: the case's second word.
- The top reads 0 where the record is that word alone on each case, whatever the position wrote. The row is `run answers <n> fixed zero`.

No other register gets this ask. A question changes one place that no form of the machine holds: the gate's bound (`cubin_safe.h`: no form matches one instruction at most). The kernel's closing store is an exact form of the machine. Once changed, no form matches it.

**What each register holds at the position.** For each register n that the kernel holds, the position's instruction goes out with n as its first source and zero as its second. The stored answer is n's value over the 648 cases, case t on thread t.

A check holds the readings against the host's thread number:
- equal to t on each case: the lane's number;
- a step of 16 a thread: the record's low word, and the register pair that it begins is the record;
- a step of 32: the index;
- equal to the case's first or second word: where the words stay;
- 0 or one constant on each case: nothing fixed.

The rows are `run answers <n> fixed lane_number`, `fixed record`, `fixed index`, `case word 0` and `case word 1`. A fixed register that no register holds at the position gets no row. Each register's reading is a line of the run's blob `fixed.txt`.

The register field's bounds come from the `.ksc`'s field rows, `rd`, `ra` and `rb`, as the register walk takes them. The stall field beside them also counts. The place that a variant changes goes out with its stall the longest, and its yield bit clear. That is the schedule that the gate lets through for an instruction that no form holds, and that the vendor's reader takes. The walks' chains go out the same way.

**Where.** It is one mode of `orior_klq_identity`, `fixed` (`identity/fixed.cu`). It runs after `frame` in the pair run's opening, and on its own as `imp protocol pairs fixed`. It reads the kernel whole from the run's `kernel.txt`, as `frame` does. Each ask goes through the airlock and into R. Dry, it says so, writes nothing, and exits 0.

**What reads the rows.**

- `orior_krs_write` writes each fixed line from its row, `fixed <name> = R<n>`. It writes `RZ` for the register that reads 0, the vendor's name for the field's top.
  - A fixed register with no row keeps the line that the ruleset gave it before the run, a hand line among them. A line gives way only to the part's row for its register.
  - The ten that the banks' asks place stay so until then, and a user may edit them.
  - A form never drops either. A word that no form of the run writes keeps the form that the ruleset gave it. A form that the part refuses moves where it belongs.
  - A register with neither stays out, with its name given, as the head's two lines are.
- The `case word` rows are the banks' asks' to read.
- A row that a run lets go, and does not put back, stays in the part's `.krf` beside its `.ksc` (`krf.oracle.tsv`). That is a k-file of removals. The run's writer reads and writes it, like the others.
  - Its line is `removed <type> <query> <reason> <row>`.
  - That is the k-file's type that the row left, the run's name as the writer names it, `replaced` or `refused`, and the row's own text whole.
  - A `.ksc` row that another row replaces under its question goes there with `replaced` (`ksc_rows_replaced_traced_by`). So does a fixed line that a row replaces in `sass.krs`.
  - A form that the part refuses goes there with `refused`, when Open 6.4 first refuses one.
  - `krf_check`, 13 checks, holds the file under `chain_check.sh`.

**The checks.** `frame_check` grows a `fixed` part:
- a register's reading, classified from a counted sequence of values, each type once (`fixed_read.h`, shared with the mode);
- the rows written, and read back as `orior_krs_write` reads them;
- `orior_krs_write`'s fixed lines from a `.ksc` with four rows, with one and with none, with `RZ` for the top.

Dry: `imp protocol pairs fixed --dry` exits 0 with its dry record. Live on sm_86: the position, zero, record, index and case word rows are in `sm_86.ksc`. `sass.krs`'s fixed lines come from them. Both went in a commit.

- **Built.** `frame_check`, 43 checks, under `chain_check.sh`. The fixed mode runs after the frame in the pair run, and as `imp protocol pairs fixed`.
- **Measured** on sm_86, over 27 asks:
  - the position at place 16 of 32, zero RZ, the record in R4, the index in R2;
  - the case's words in R0 and R7;
  - no register that holds the lane's number at the position.

  `sass.krs`'s zero, record and index lines come from the rows. The eleven others keep their hand lines until rows replace them.

- **Deferred.**
  - `fixed_opening_read` in `fixed.cu` and `khw_opening_read` in C read the opening row apart: two readers of one row.
  - `fixed_given_read` cuts a fixed line that the ruleset gave if it is longer than 255 bytes.
  - A second live fixed run answers the position and zero asks from R. It puts the ten readings again, since R does not store a reading's values.
  - The ten fixed registers that the banks' asks place keep hand values that collide with the rows: bodies and record are both R4. That holds until Open 6.1 replaces them.

## The frame forms asked (Open 6.4, the frame)

**The kernel that the system accepted holds the frame's forms, and each is the part's answer.** The first cut of Open 6.4 is the forms that the kernel's own places are:
- `thread_idx_x` and `block_idx_x`, which S2R reads;
- `word_set`, which MOV writes from a number;
- `global_load_constant_word`, the loads, and `record_store_word`, the stores;
- `return` and `exit_if`: EXIT bare and guarded.

The kernel's arithmetic places, IMAD, IMAD.WIDE and ISETP, are the ladder's and Step 6's, and answer nothing here. The ladder's relations are the host's arithmetic. A frame relation is what the host computes for a case from the launch and the case alone.

**The frame round.** The teacher (`khw_learn/khw_learn.c`) puts it after the first round. Each place of the kernel from the opening on, apart from the position and the unreached ones, goes at the position. That place alone changes, over the union's cases. The round's questions go pooled, and carried together through the airlock, as each round does. Each goes two ways:
- as it stands;
- with the field of the instruction word that holds each operand run of the position's own form set to the register that the kernel stores. The part's `.ksc` gives the fields. The field of the relation's first word goes to the record's register instead. A load or a store reads that field as an address, and the record's register holds one.

The rules of the round:
- A `number` candidate reads only where the instruction holds the constant in its bits. A constant that the place computes from the launch is no number.
- A place whose guard field holds a predicate goes twice: as it stands, and with the guard at PT.
- The unreached encoding goes at the position as one more question of the round, named nothing. A candidate whose answers are nothing's on each case gets no reading.
- The kernel loads the case's second word into the register that it stores, before the position. A place that leaves that register alone answers as a load of the second word would, and answers no relation.
- The question fixes its launch shape: 32 threads a block, and the blocks that the cases need. Thus the host knows each case's lane and block.

Nothing names a place beforehand: what it answers decides.

**The frame relations.** The candidates are what the host computes for case t:
- `lane`: t within its block;
- `block`: t's block;
- `load`: the case's first word, or its second;
- `store`: a register's word that stands in the record's second word, with the first left as the position found it;
- `exit`: the fill word that the carrier leaves in a record that no lane wrote, which the run channel names;
- `number`: one constant on each case;
- `dim`: the threads a block, which the launch alone sets, and the part reads from the constant bank's first word;
- `parameter`: the count that the launch hands the kernel among its parameters. That is the threads that it gives a case each, read at the count's place among them, past the cases' address and the records'.

**The parameter.** The kernel's own places read the count from the constant bank.
- The opening's places go with the field that the `.ksc` names `immediate` set to 0, and to each immediate that a kept place holds.
- A place that then answers the count on each case is the parameter's form.
- Its register pass keeps the offset run as the constant bank's operand, with a place: the parameter's place among the parameters.
- Where the parameters begin in the bank, and the unit that the offset counts in, are facts of where an operand lies. They go to the part as asks (P14). The vendor's writer prints the operand from the part's answers alone.
- A place that answers the block size, and holds it in the field that the `.ksc` names `immediate`, is a number, and names no dim.

**The candidates of the round** are the kernel's kept places, and the opening's own before them. The part ran those as well, and each question drops them.
- Each goes as it stands. Past the variants above, each also goes with the field that the `.ksc` names `immediate` set to 0: the constant bank's first word.
- The register pass keeps the offset run of a `dim` form as a constant run, and not a parameter's.
- The vendor's writer prints the constant bank's operand from it, `c[0x<bank>][0x<offset>]`. The bank comes from a second constant run, where the walks found one.

The gate reads them as it reads the ladder's candidates: a conjunction over the cases. The first survivor is the form's relation. A place that answers none enters no form. The accepted kernel's places then answer:
- S2R: lane and block;
- MOV: number twice;
- LDG: load twice;
- STG: store four times;
- EXIT: exit, bare and guarded.

**A frame form.** A place that answered is a form of the working set, under `frame.<relation>`. It sits beside the ladder's `ladder.<relation>`, the two written alike in the answers and the working set. It goes through the turns, the register pass, the widen, the costs and the vendor's names, as the ladder's forms do. Its tuple's places are the relation's: the destination, the address, the offset or the number, the guard, and the register stored.

**The fields.** A frame form's turning case is four cases: the threads 0, 1, 33 and 34, at 32 a block, whose lanes and blocks differ. A turn counts where any of the four answers changes. The register runs go in two rounds.

**Round one: the address.** Take each field of the instruction word that holds an operand run of the position's own form. It goes whole to the index's register, then to the record's. The part's `.ksc` gives the fields, and names those two registers in its fixed rows. Both hold addresses.
- A field whose two answers differ, one of them the relation's, is the address.
- A load's address is a place of its tuple.
- A store's address is an operand that the form holds and does not print as a place, since the record is where a store writes.
- The runs that the turns found inside it give way to the field.
- The turns alone find no address field. Each bit of it, turned, reads through a register that holds no address.
- No run reads as an address through such a register, which faults the part.

**Round two: the rest.** Each run left goes to 0, and to one more value:
- a run inside the field that the `.ksc` names `immediate` goes to 4, the aligned offset of the record's second word. A load and a store answer that apart, and a number answers as itself. Thus no load or store goes at an offset that the part refuses.
- each other run goes to the register that the kernel stores, and reads as the ladder's do.

**What the rounds leave.**
- Take a form that then holds no run at a place of its relation's tuple, apart from exit's guard. It answered no relation that it holds a field of. It is void. The working set keeps it, so that it gets no second put. No pass asks it, and it is laid out nowhere.
- A run that answers two ways, and takes no place, is an operand that the form holds and does not print. It keeps the bits it had when the reader saw it: S2R's special register.
- The variant put with PT finds the guard. Its turns bring the lane back, and the run that does is the guard, a predicate operand.

**The names.** The vendor's writer names a frame form as it names the ladder's, from its table and names only.
- Each operation row's reads gains the frame relations that it answers for: S2R `frame.lane frame.block`, MOV `frame.number`, LD `frame.load`, ST `frame.store`, EXIT `frame.exit`.
- The type row reads the relations that take a type. Thus a relation that no type row reads takes no prefix.
- A predicate run prints as the vendor writes a guard, before the operation.
- The qualifiers that a load or a store carries stand as open as they do for the ladder's forms.

**`orior_krs_write`.** A table beside the word web, `frame_forms.tsv`, names only, maps each frame relation to its schema form, and the order of its places:
- lane to `thread_idx_x to`;
- block to `block_idx_x to`;
- number to `word_set to value`;
- load to `global_load_constant_word to address offset`;
- store to `record_store_word offset from`;
- exit to `return` where the guard is PT, and to `exit_if where` where it is a predicate.

The one exit form, read with its guard, writes both rows: `return` with the guard struck. The vendor writes a guard at each predicate as none. The forms land in `sm_86.krs` beside `word_add`. A form that the run hands none of keeps its line.

**The checks.** `frame_relation.h`, a C header of the frame relations' host answers, serves the teacher and a check under `chain_check.sh`. The check holds each relation on cases of a known shape. A forms blob written by hand checks `orior_krs_write`'s map.
- Dry: `imp protocol learn dry 1 --leave none` puts the frame round through the airlock, with nothing launched.
- Live on sm_86: the frame forms in `sm_86.khw` and `sm_86.krs`, both in a commit.
- The cross reads each frame question before the part does, as it reads each round.

- **Built.** The teacher's frame round, read against nothing, with its fields in two stages, and the vendor's names by relation. `orior_krs_write`'s table of names, checked by `frame_check`. The relations, checked by `frame_relation_check`.
- **Measured** on sm_86 (`imp protocol learn discover`, `turns` and `registers`, then `write krs`, each `--leave all`):
  - The frame round puts 63 questions with nothing, and 7 places answer.
  - They are S2R `lane` and `block`, MOV `number` 0x20 and 0x10, LDG `load` of the first word, and STG `store` of the second. The last is EXIT `exit`: the guarded place's PT variant and the bare EXIT are one form.
  - The register pass classifies all 7 in 96 asks. It finds the load's and the store's address each through the index and the record. The store's is an operand with no place.
  - `sm_86.khw` names S2R, MOV, LD, ST and EXIT. `sm_86.krs` holds `thread_idx_x`, `block_idx_x`, `word_set`, `global_load_constant_word`, `record_store_word`, `return` and `exit_if` beside `word_add`.
  - The first live round, before nothing and the two stages, put 62 questions. 12 of 13 answered `load` of the second word, and the part refused 22. After, the vendor's reading withholds 35 of 63 before the part, and the part refuses 7.
- **Measured**, the course (`imp protocol course --leave all`):
  - The frame round keeps the opening's `MOV R7, c[0x0][0x0]` as `dim`.
  - Rule 13 withholds its turns of the constant offset's bits past the bank, before the part.
  - The guard's bits 12 to 14 are a run of their own: a predicate with no place. Bit 16 is the destination's. 40 to 46 are the constant's, and no parameter's.
  - The register pass classifies it. `sm_86.khw` names MOV `frame.dim`, and `sm_86.krs` holds `block_dim_x to = MOV {to}, c[0x0][0x0]`.
  - The course keeps an opening MOV that answers the count that the launch hands the kernel, as `parameter`. Its offset's run is at bits 42 to 44, with the parameter's place.
  - `parameter_load_word` waits on the parameters' base and the offset's unit, asked of the part.

- **Deferred.** The destination runs are a bit wide, 18 to 18, as the ladder's are. A form's text reads R1 for R7. The field positions from the operand runs cover it, for ladder and frame alike. The store's address field, bits 24 to 31, answers the index and the record alike in the register pass. It stays a register run with no place.

## The ladder's words asked (Open 6.4, the second cut)

**A mark names the take forms.** The vendor writes a word taken away as an operand negated, `-R7`, and no operation of its own.
- The working set holds the take forms that the widen finds in IADD3, read as `ladder.take`.
- The vendor's table names none of them: no operation row reads `ladder.take`.
- The table gains a type of piece, `mark`: `mark - ladder.take`. That is the mark that the vendor puts on the operand at the relation's second word, the word taken away.
- The vendor's writer puts the mark on that operand. The machine file keeps it as the form's (`sass_machine.h`).
- The placed text carries it before the place, `-{1}`. `orior_krs_write` writes `word_sub to left right = IADD3 {to}, {left}, -{right}`.

**A flag prints as nothing.** A run of one bit with no place is a flag that the form's encoding holds, IADD3's negate bits among them. It prints no operand. The machine file keeps it among the form's runs past the operand count, as it keeps the guard. A wider run with no place prints as a register, as before.

**The vendor's tables.** The vendor's disassembler carries its own description of each architecture's instruction set, and of the latencies between operations, packed. As it runs, it unpacks the one architecture that a cubin names. `tables` pulls both off it:
- nvcc compiles a three-line key kernel to a cubin for each architecture that it lists;
- the disassembler for Linux comes once from the vendor's archive, at nvcc's own version;
- it runs over each cubin in the harness's Ubuntu image, with a library of ours loaded before the C library (`tables_intercept.c`);
- that library writes out each block that the program lets go or still holds as it ends, and each copy that it makes;
- the funnel reads the two tables off that capture (`orior_tables_funnel`, `tables_funnel_check`).

**The instruction set** is one block that the disassembler holds packed.
- Its first word is its own byte count. Then come blocks, each headed by its unpacked and packed byte counts.
- Each block is an LZ4 block whose matches reach back into the blocks before it. The first unpacks to 16 KiB.
- Unpacked whole, it is a few million bytes. It names the architecture, its registers, parameters, constants and tables.
- Then comes one `CLASS` for each form, with its `FORMAT`, `CONDITIONS`, `PROPERTIES`, `PREDICATES`, `OPCODES` and `ENCODING`.
- The conditions name what the vendor refuses: `OOR_REG_ERROR`, `MISALIGNED_REG_ERROR`, `INVALID_CONST_ADDR_ERROR`, `MISALIGNED_ADDR_ERROR` and `ILLEGAL_INSTR_ENCODING_ERROR`, among others.

**The latencies**, `OPERATION SETS` and the tables after it, unpack a block at a time into one buffer, and copy out of it. The copies out of that buffer, in order, are the table.

Both are the vendor's writing (P11). They stand beside its other tables under `build/vendor/nvidia/tables`, as `<arch>_instructions.txt` and `<arch>_latencies.txt`. The course's first step pulls the part's once, and keeps them. `tables <arch>` pulls any other architecture's. What they are for:
- the gate's reading, before the part, of a constant-bank operand's bounds, and of the register and address rules that the vendor itself refuses;
- the seeds, and the cross's reading of what is legal;
- the names;
- the costs pass's cross-check: the vendor's latency is a lower bound that the measured cost does not fall under;
- the writer that lays an instruction out from the `ENCODING` tables alone, for any architecture that the disassembler names, without nvcc.

**The seeds.** The widen reaches no operation past IADD3 one bit at a time. `learn seed <listing>` reads one instruction of each operation key, with each of its modifiers, off a listing of the vendor's compiler (`orior_sass_listing_seeds --modifiers`). The program gets the listing's full path, because the run reads a file at a path under its top.
- It sets the register fields that the position's form covers to the position's registers.
- It asks each at the position over the union's cases. The seeds go in pooled rounds, as the widen's questions do.
- Beside each seed, it asks one variant for each register field of the layout that the position's form does not cover. That is a third source, or a shift's pair register. That field goes to the zero register that the part answered for. The part decides which variant is a form.
- A seed that answers a ladder relation enters the working set. It goes through the turns, the register pass, the widen and the names, as each form does. One that answers none enters nothing (P8).

The listing is the measuring stick's, `build/measuring_stick/measuring_stick_nvcc.sass`. It is the C of each question that the host computes, as the vendor's compiler writes it. It holds SHF, IMAD, LOP3, ISETP, SEL, MOV, LEA and the memory operations. The cross holds a memory operand at the position before the part.
- The shifts answer `up` and `down`, and the multiplies `product`.
- The bitwise operations, the comparisons and the selects answer no relation of the ladder. They wait for the walk of their own (P11's Steps 4, 6 and 7).

**One form stands for the encodings that answer as it does.** Two encodings that the part answers alike for, over each case, are one form of the protocol. Nothing that the protocol asks tells them apart.
- Take a turned encoding that answers the relation of the form that it came from. It differs only in bits of the turned range outside the form's placed runs. It is that form, and enters the working set nowhere.
- Only a turn that answers another relation is a form of its own: for example, the negate bits' take off an add.
- The working set read in at a pass's start keeps one form for each answer. It keeps the oldest of the forms that answer alike and hold the same runs, which the machine file and the part's `.ksc` name. It lets the rest go.
- A form that holds no runs yet stands for nothing. Nobody knows yet which of its bits are its operands'.

The set so kept has room for the frame round's forms and the seeds', before the widen fills the rest of it (`standing_check`).

**The turning case.** The register pass reads a run of a ladder form three ways, over one case of its relation:
- as the destination, where the run set to either register leaves the answer at the second word;
- as the first source, where it reads the second word twice;
- as the second source, where it reads the first twice.

The turning case is the first case of the relation whose readings stand apart. Its words differ, and the answer differs from both. The relation over each word taken twice differs from the second word, and from the answer.
- A case whose readings coincide would place a run by a coincidence. The shift up over (1, 2) gives 1 shifted by 1, equal to 2, and reads the amount's run as the destination. Its case is (3, 4).
- A classified form with two runs on one place came from such a coincidence. Its register pass runs again.
- `turning_check`, under `chain_check.sh`, holds the case of each relation to the rule, and the shift up's to (3, 4).

**The costs.** Cost ranks a word with more than one form (P6). The costs pass asks the part once for each form that the machine file names: one an operation and operand shape. Those are the forms that a word of the web comes from, and that cost ranks it among. The working set's thousands of variants and fragments behind each write no word of their own, and get no ask.

The pass is the order's many links in one ask (Q5).
- Each form goes KHW_COST_COPIES times over from the position on, in a question of its own. The kernel's places before and after it stay as the part accepted them, over its relation's cases.
- The question reads `SR_CLOCKLO`, the cycle counter of the multiprocessor, before the copies and after them, each through `S2R`. Each thread stores the difference.
- An add of nothing waits for the first read before the copies start. The same question with no copy goes first: the reference for each form's reading (Q2).

The gate holds a second instruction that no form holds, and a costs question holds thousands of one. So, before the questions, the vendor's writer lays the gate's file out again, in its `costs` mode.
- The kernel's places go as its `gate` mode lays them, then the forms that the part answered for, as `final` does.
- Each copy has the encoding of its form, with the scheduler's bits that the engine writes for that form before a second copy. The stall that the form was first seen with belongs to the listing that it came from, and it is no property of the form.

A form's cost is the least count of its 1024 threads less that of the reference, in cycles over the copies. Its spread is the most count less the least.
- Each is a row of the part's .ksc: `run answers <least> cost <low> <high> <spread>`.
- Each cost row before goes to the .krf, since one reading stands for each form.
- Where the two reads alone give no cycles, the register is no counter, and the pass keeps nothing.

**The unit of a cost is a core cycle** (P13). The part spends a count of cycles on a form, and that count is the same at each speed of the core clock. A count of nanoseconds is not: the core clock is 375 MHz at rest and 1770 MHz under load.

**The part answers the read of the counter.** The `S2R` form of `sm_86.khw` holds the whole number of the special register, bits 72 to 79. The part answered it for the lane (`R33`) and the block (`R37`). The costs question puts it at `R80`, and the two reads advance.

- **Built.** `costs_pass.c` composes the question from the part's ruleset, as the stale and the late passes do.
- **Measured** live, `learn costs --leave none`, `IADD3 R7, R0, R7, RZ` at 11 counts of copies: 0, then 4 doubled to 2048. The least is 41 cycles and 5 for each copy, with no remainder at any count. The spread of 1024 threads is 3 to 9 cycles.

| copies | least | less 41 | a copy |
|---|---|---|---|
| 0 | 41 | 0 | |
| 4 | 61 | 20 | 5 |
| 64 | 361 | 320 | 5 |
| 512 | 2601 | 2560 | 5 |
| 2048 | 10281 | 10240 | 5 |

- **Measured** live, two runs, with no fault. The add and the two takes of `IADD3` each cost 10240 cycles over 2048 copies in both, at a spread of 6 to 8. Each copy stalls 5 cycles, as its own encoding does.
- **Measured**, the same copies in nanoseconds, between two stamps of the part's clock. One form reads 5120 in one run and 36864 in the next. Through the timer register, the reads of the BAR0 driver hide the copies, and each form reads 0.
- **Measured** live, each copy at the stall of its own encoding, `--leave none`. The cost is that stall: 4 cycles at a stall of 4, 5 at 5, 6 at 6 and 13 at 13. One operation, `ISETP.LE.U32.AND`, costs 4 in one form and 13 in the next. A rank off such a cost chooses by the listing.
  - Below a stall of 4 the count stays near 4: 3.98 at 3, and 3.58 at 2. Each block of 256 threads puts two warps on a scheduler. That can be the cause, and no run checked it.
- **Measured** live, each copy at the stall of the engine, `--leave all`, with no fault. `sm_86.ksc` holds no pair, and the engine writes the longest stall. 30 of the 31 ladder forms of `sm_86.khw` each cost 30720 cycles, 15 a copy, and the file holds the 30 rows.
  - One run had 139 pairs of an earlier `pairs stall` in the file, and stored nothing. In it, 5 forms cost 4 cycles: the add and the two takes of `IADD3`, and the two forms of `ISETP.NE.AND`.
  - The other 25 cost 15 in that run too, because those pairs name none of them before a second copy.
  - The gate holds one form back, `ISETP.LE.U32.AND R0, R7, R8` at `000fc80003f03070`, for a register that the kernel does not allot.
- **Read.** A cost follows from the pairs that the part answered. With no pair, the forms are one cost, and P6 keeps the form that the ruleset has.
- **Built.** A stored form whose name holds `U32` reads back as one whose sign the part answered (`khw_machine_form_answered`). The gate's file then names it as the machine file does. `relation_check`, 151 checks.
- **Open.** The pass leaves the wide forms and the frame forms.

`pairs cost` costs the vendor's placed forms the identity's own way: `SR_CLOCKLO` around sixteen repeats, at a link of a chain of ours. It stops at the ruleset read until the ruleset reads whole (Open 6, item 6).

**The words.** `orior_krs_write` writes `word_sub` from the take forms, and `word_shl` and `word_shr` from the shift forms. It writes `signed_word_shr` where the part answers `down` read signed. `product` writes no word of the web, and stands in `sm_86.khw` as MUL or MAD.

**The checks.** `naming_check`, under `chain_check.sh`, holds the vendor's writer's texts on forms written by hand:
- a take form with the mark on its second word;
- a flag bit that prints nothing;
- the frame forms' texts, as the first cut measured them.

`cubin_listing_check`, beside it, holds the cut of a cubin's listing into each kernel's, as the vendor prints a kernel's code read alone. That is its instruction lines, each label put as its offset, and a branch note put as the one space that a raw read prints.

Dry: `learn dry 1 --leave none`. Live on sm_86: `learn seed build/measuring_stick/measuring_stick_nvcc.sass`, `turns`, `registers` and `discover`, each `--leave all`. Then `write krs --leave all`. `sm_86.khw`, `sm_86.krs` and the record went in a commit.

- **Built.** The mark and the flag in the vendor's writer, checked by `naming_check`. The seeds from the listing, with their modifiers, and the zero register in each field that the position's form does not cover. The widen walks the newest classified forms first.
- **Measured** on sm_86:
  - The seed round asks 2280 seeds, the vendor holds 1355, and the part refuses about 210.
  - 18 answer a relation: product once, down once, add and take sixteen times. The register pass classifies the 18.
  - The discover pass widens 4565 forms: 58 product, 52 down, one up and 421 take among them.
  - The turns pass turns them over 437304 asks, with no fault. The register pass classifies 943 of them.
  - `sm_86.khw` names IMUL, ISHF.U32 and ISHF, beside the IADD and IADD3 take forms. `sm_86.krs` gains `word_shr` as `ISHF.U32 {to}, {from}, {bits}`.
  - `word_sub` goes as `IADD {to}, -{right}, {left}`, and `word_mul` as `IMUL {to}, {left}, {right}`. Take a word that the ruleset gave no form, whose survivors' costs sit inside one spread (P6). Its text comes from the survivor with the fewest operands whose text carries each word.
  - `word_shl` goes as `ISHF {to}, {from}, {bits}`, once the register pass reads the up form over a turning case whose readings stand apart.
  - 378 classified forms with a place claimed twice get a new ask, in one round of 6076 asks, with no fault. The shift amount's run takes the second source's place.
  - The register pass's round of 7040 faulted the part on hundreds of launches. Then the stop acted only at the round's end (the airlock section).

## The timer register, found by asking (Q1, the device half)

**The clock is a timer register.** The cost of an ask is the advance of a timer across it. Nothing assumes the timer's address.
- The ADVANCES qualifier goes to each register of a span of the part's BAR0 registers. The first that advances is the clock (`query_put.h`).
- The registers read through the BAR0 driver (`src/cu/transpiler/vendor_bin_layouts/nvidia/scaffolding/`). That is a kernel service that maps the part's 16 MiB of BAR0 registers read-only, and answers bounded reads of them.
- Nothing writes the part, and the vendor's driver gets no ask.

**The ask.** `learn clock [<from> [<words>]]` runs `orior_bus_clock` (`src/cu/transpiler/vendor_bin_layouts/nvidia/bus_clock.c`) through the run.
- It takes the span's first byte offset, and its count of words, in hex: 0x9000 and 0x400 where the words give none.
- It reads each register once, and again up to ten times until it differs. The step rule is the ask's own (`query_advanced`).
- Each register asked is a line of the run's `clock.txt`: `<offset> <bit> <step>`.
- The part's .ksc keeps the first register that advances as `run answers <offset> clock address`. The row before it goes to the .krf.

The span is where the asks start, and not an answer. The part answers which word advances.

**The carrier reads it.** With the clock named, the carrier opens the BAR0 driver as it reads the machine file. It reads the word before and after each launch that it times (`cubin_run/cubin_run_clock.c`).
- The launch's cost is the advance, in the clock's count.
- The answer carries `clock address <offset>` after its `timed` line. The channel keeps that as the question's `clock_address`.
- Where the part names none, or the BAR0 driver is out of reach, two stamps of the part's nanosecond clock time each launch. One kernel writes a stamp before the launch, and one after it (`platform_device_bounded_nanoseconds`). The answer then carries no such line.
- The teacher says which clock timed the kernel's relation.

**The BAR0 driver for the next person.** The query reads the service controller before it asks (`QUERY_LISTENER`). Where the service `GpuBar0` is not running, it says the one command that installs it: `pwsh -File install_bar0.ps1 -Sign`. That runs elevated, with the machine in test-signing mode.
- It finds BAR0 by the card's 16 MiB memory range.
- It signs the built driver with a test certificate, and starts the service.

The reader `mmio_read_check` proves BAR0 live by the chip name at offset 0.

**The checks.** `query_put_check` holds the step rule: a register that nothing writes reads as no advance, and the host's interrupt time advances. Only a live part checks the BAR0 driver and the span, since no host without the part answers at BAR0.

- **Measured** on the RTX 3070, sm_86:
  - The service installed and started on BAR0 at 0xFA000000.
  - `PMC_BOOT_0` reads b74000a1: architecture 0x17, implementation 4, revision A1.
  - `learn clock --leave all` from the window (query138): of the 1024 registers from 0x9000, two advance. The first, at 0x9400, advances by 2016 between two reads. `sm_86.ksc` keeps `run answers 00009400 clock address`.
  - `learn registers --leave none` from the window (query140), with the carrier reading that word around each launch. The kernel's relation over 100 launches reads 7097600 counts together: the least launch 42336, and the most 331744. The answer carries `clock address 9400`.
  - The register pass classifies 377 forms over 6066 asks, with no fault.
  - A launch read this way carries the BAR0 driver's two reads in its count, about forty microseconds. The reference ask takes that off (Q2).
  - This register times a launch, and `learn costs` does not read it (the ladder's words, the costs).

## The airlock holds the run (the pass stop)

**A panic ends the pass.** A launch that faulted the part, or hung, is a panic. The carrier hands its answer on as one. The line halts, and the conference that the refusal calls rules on it.
- The overseer closes the line where each party reads the cause as the question's own. R then holds the encoding off the part for good.
- After the overseer rules, the run carries no further question. Each question put after it is withheld, as the run stopped on a panic. That holds in a dry run as in a live one.
- Each pass of the teacher ends with what the rounds before the panic left.
- One panic a run. A pass that stopped says so once on its console.

**The driver's errors are a panic.** The listener subscribes to the display driver's error events in the system log: nvlddmkm, at the levels critical and error. It stamps the launch under way as faulted on any of them. The stamp is a panic, as the part's own fault is. The rule is rule 8 of the gate (`cubin_safe.h`): the part's fault telemetry is the driver's word as well as the part's.

**The checks.** `scheduler_check` holds the stop at a round's end:
- a panic on the dry channel's line, ruled, and each question of the round after it withheld with the stop's reason;
- the round goes on past a clean refusal. The carrier ended clean, and the conference ruled the cause the question's own instruction: an encoding that the part refused. There the line closes, and the next panic ruled on stops the run.

A dry channel reaches no part, and its rounds pass the airlock with no gated list. No check verifies the stop between a round's carrier processes: only a carrier of the check's own that panics would hold it.

Dry, `learn dry 1 --leave none`. The kernel's round and the frame round go through the airlock, with the cross reading each. The position comes from the costs copied beside the dry machine file. It exits 0. The window launches each pass, and shows the run's line and its readings (the run, the panel).

- **Built.** The stop in the run channel (`run_channel_panic_ruled`), checked by `scheduler_check`. Rule 8 of the gate names the driver's events.
- **Measured** dry: `learn dry 1 --leave none` puts its rounds through the airlock with nothing launched, and exits 0.
- **Measured** live on sm_86, through the window: the costs pass of query134 and query135. That is 19 rounds of one question each, through the cross and the carrier, with no fault. The queue paced the launches.

## The round, a window at a bound

**A question keeps no case in its record.** The record of a question points at its rows of cases and at its rows of answers. It has one row of each for each case. The holder of the question owns the rows (`run_channel.h`). A holder can fill its cases before it knows their count. It keeps the rows of one question at the max count of cases, `RunRows`, as a static at the bound.

**The round of the learn is a window.** The rows of a round are one static table at a bound, `KHW_ROUND_ROWS`, 2^18 rows of cases and answers, about 10.5 MB. A question of the round takes its rows after those of the question before it. The round is full where its rows are full or where its questions are `SCHEDULER_ROUND_MAX`. Each pass puts as many questions to a round as the rows hold, and puts the rest in the rounds after it. One question at the max count of cases fits an empty round.

The pool of the program is 256 MB and holds no round.

**The identity's questions share their cases.** A cut reads the cases of its own question. The answers of the cuts go after their records in one array, at their count (`cuts_queried`). The two sides of a pair read the cases of the pair's question, and one cell holds their records and their answers. Each pair's question has its rows after the records in the one cell of the pairs.

- **Built.** The rows and the window, checked by `relation_check`. **Measured** dry (`learn dry 1 --leave none`): `orior_khw_learn` peaks at 680 MB of private memory, the pool and the statics. With the cases in each record and the round in the pool, it peaks at 2463 MB. The pass writes the same lines, and opens R in the pool. `chain_check.sh` passes, 1961 checks.
- **Built.** The frame round reads the round whole before it queries a field (`khw_learn.c`). It reads each variant that answers a frame relation into a static table at the bound of the round, `KHW_ROUND_ROWS / FRAME_CASES` questions. Then it empties the round. Then it names the forms in their order and queries the fields of each. The rounds of the fields take the rows of the round only after the call reads them.
- **Measured** by `frame_round_check` on the check's carrier: a lane place and a block place, read in one round with `discover` 0. Before the change the round keeps the lane form alone, and the block place reads the answers of the lane form's turns. After it, the round keeps both. `chain_check.sh` passes, 1966 checks.
- **Measured.** The carrier of a live pass holds about 5.3 GB of private memory after its first question, and its working set stays small. The device pool sets the stack of each device thread to `PLATFORM_DEVICE_STACK_BYTES`, 64 KB. The take of a device cell calls through registers, and its stack has no static size. The driver keeps that stack for each thread that the part can hold. Windows commits it to the process and does not put it in host memory.
- **Measured** by a probe on the part. The context alone has 242 MB of private memory, and its working set is 117 MB. A stack of 1 KB adds 2 MB, 16 KB adds 1091 MB, and 64 KB adds 4425 MB. The working set and the free memory of the host stay the same.

## The memory forms asked (Open 6.4, the wide frame)

**A wide frame form moves two words.** A wide frame form reads or writes the pair of registers R6 and R7 at one address. The round asks each wide seed twice, once for the low word and once for the high word. Its cases set words 2 and 3 from words 0 and 1: word 2 is word 1 inverted, and word 3 is word 0 inverted (`wide_case_words`).

**The first stage asks nothing.** A 64-bit access through the index or through the record misaligns in one of the two, because R4 is the record minus 4. The airlock refuses that access. The address of a wide frame form is the field of the kept frame.load or frame.store run whose operand is an `address`.

**The seed of a parameter comes from the vendor's table.** The listing holds no LDC.64. The reader of the vendor's instruction set builds the encoding of a class from its fields. A field takes the opcode, a fixed value, the default of the FORMAT, an operand that the caller gives, or the row of a table.

`orior_sass_listing_seeds --table` prints LDC.64 R6, c[0x0][0x160] after the seeds of the listing. The base of the parameters, 0x160, is the vendor's text in `sm_86.krs`. For the seed it is a choice, and no fact of the part.

**LDG.E is LDG.E.CONSTANT to the protocol.** The two differ only outside their operand runs, and both answer frame.load. Thus the rule of one form (`khw_form_is_for`) takes LDG.E as the kept LDG.E.CONSTANT.

- **Built.** The wide frame relations and their fields, checked by `wide_relation_check` and `relation_check`. The encoding of a class and the seed of a wide parameter, checked by `tables_read_check`, 77 checks. The seed step of the learn gives the instruction set of sm_86 to the seeds. `chain_check.sh` passes, 2128 checks.
- **Measured** on sm_86 by a probe, compiled with `ptxas -O0` so that the loads after the store stay. A thread stores a new word, then loads it through LDG.E.CONSTANT and through LDG.E. Warmed by an earlier CONSTANT load or cold, both loads read the new word in 2048 of 2048 threads. A question that stores before the load cannot tell them apart. Thus LDG.E gets no form, and `global_load_word` has none.
- **Measured** off the part. The instruction sets of 12 architectures, sm_75 to sm_121, read whole. Each encodes LDC.64 R6, c[0x0][0x160] as 0x00005800ff067b82 0x000fc00000000a00, as nvdisasm reads it. The name of a list in them runs to 97 bytes. The reader bounds a name at 128 bytes and refuses a longer one with its line.
- **Measured** off the part, the conditions on the registers: a class of sm_86 has up to 200 of them, and one of sm_120 has up to 1585. The longest runs to 481 bytes on sm_86 and to 2078 bytes on sm_90. The reader keeps them as one table of the set, counted first and then filled. Each holds its text in 2112 bytes, and a class names its first condition and their count. A longer condition refuses the text with its line. All 12 instruction sets read whole, and each gives the seed of LDC.64.
- **Measured** off the part, the fields of the classes. A field's operand runs to 117 bytes on sm_86 and to 290 bytes on sm_90, and 387 single-field lines of sm_86 pass 47 bytes. A field holds its operand in 320 bytes, and the fields of the set are one table, counted first and then filled. A size list names up to nine choices, as `/SZ_U32_32_S32_U64_64_S64_F32FTZRN_F16x2RN_F64RN` of ATOM, and a list holds 16. A count after an `x` multiplies a choice: F16x2RN reads 4 bytes. A field, a name or a list past its room refuses the text with its line, and all 12 instruction sets read whole.
- **Measured** off run 203, whose records filled the region of the run at 570 MB. The vendor's output of each read of the cross, `run_<reader>_<call>`, is 281 MB in 3812 records. The raw runs that the cross gives the vendor, `:msq_stream_0`, are 92 MB in 3812 records. The question, the cases and the answers' container of each ask are 116 MB, a new set on each of 50 rounds. The listing and the record read in whole are 17 MB each. The k-files are 27 KB: `sm_86.khw` and `sm_86.ksc`, two records each.
- **Built.** The cross gives its two records to streams of the .qry. `qry_member_streamed` writes the stream in the member process, and no record of the run holds the bytes. `msq_read` gives the output of each read to `qry_member_handed`. The run then holds `@run_<reader>_<call>`, whose blob names the stream that holds the output.
  - The writer places no file for that name, because it holds no `/`. `qry_files_check` holds both: a streamed name has no record, and a handed record names its stream. `chain_check.sh` passes.
- **Measured** dry (`learn dry 1 --leave none`, run 205), 22.7 MB of records. The run holds no `:msq_stream_` record. The output of the 54 reads of the cross is in 54 `@run_` records of 3024 bytes in all. Each names a stream that holds the whole listing of its read, 2518 and 3477 bytes in the two read back. The rest is the record read in whole, 17.3 MB, and the instruction set of the vendor, 4.5 MB.
- **Built.** A k-file is a file on pages (`file_paging.h`). A walk reads its lines a window at a time and copies each line into the caller's room. A line longer than 16384 bytes refuses the read. An edit is one put of the lines that it writes.
  - The write puts the pages into a stream of the .qry, and the record `@<name>` names that stream. A list of lines that is no file is a fixed table, one cell at its count.
  - `kdm_check` holds a k-file written in a run, 37 checks. The run holds `@<name>`, no record of the plain name holds a blob of it, and it reads back. `kdecode_check` reads the `@` record in the k-file's row of the table of files. `chain_check.sh` passes. `lng_check` over the tree gives the same output as before the change, 0 defects and 92 findings.
- **Built.** A run that drops a record places none of its files. The writer counts a record that has no room in the run or the schedule. Where the count is not 0 as the run ends, the writer puts its account, places no file, and ends with 1. The stop of the query crate and the stop of a script's run read that exit, print the .qry with the reason, and fail.
  - `qry_dropped_check` starts a writer with 1 MB of records, files a small file, then a file of 2 MB. The writer ends with 1 and the small file is not in its place, 7 checks. `test_query_run` holds the stop of the crate, 12 checks. `chain_check.sh` passes, and the CLI suites pass, 4750 checks.
- **Measured** live on sm_86 (`learn seed build/measuring_stick/measuring_stick_nvcc.sass --leave all`, run 207). The plain seeds: 2276 asked, 265 entered. The wide round: 3785 asked, 0 entered. The wide frame round: 11 asked, 0 entered. The gate holds 15188 questions under its rule 2, all at byte 2176, the first load of the kernel.
  - The gate's machine is the kernel's 32 places, each its whole encoding. The wide arrangement writes that load to R6, and in the low half the store after the probe to R6. Neither encoding is a place of the kernel, and the stall of each is short of the longest. Thus the gate holds every wide question before the part.
- **Built.** The gate's machine holds the wide places of the kernel, each whole. The first is the load before the probe place, with its destination field at R6. The second is the store after the probe, with its register field at R6.
  - The runs are those of frame.load at its destination and of frame.store at its register. They are in the machine file as the pass found it. Each widens to the narrowest field of the .ksc that covers it, as the teacher widens it. `kernel_blob.h` states the two places and R6 once.
  - `naming_check` holds the runs and the two places, 41 checks, and `frame_check` the field that covers each run, 86 checks. `chain_check.sh` passes. Dry (run 208), the gate reads 34 places, the kernel's 32 and the two wide.
- **Measured** live on sm_86, a bisect of the wide round (runs 211 and 212, `--leave none`, a teacher edit made for the run and taken out). The bisect puts IMAD.WIDE.U32 R6, R6, R7, RZ after the first load, in place of the load to R7. It writes R6 the low word of w0 times the value left in R7. The 19 IMAD.WIDE seeds alone at the probe place answer the product in both halves. 8 of them enter the working set as wide.product and wide.product_add.
  - The full round, 3785 seeds in rounds of 3744, 3744 and 82 questions, puts the same seeds at the same place, and none enters. Thus the part answers the seed, and the loss is in the full round.
- **Measured** live on sm_86, the full wide round again from the working set of run 209 (`--leave none`, a teacher edit that prints only). The place is that of run 209, and the list is not. This run read the R that run 209 left. R answered 10301 of its questions where it answered 5193 in run 209, each question that the vendor blocked in run 209 among them. 3785 asked, and 8 enter as wide.product and wide.product_add, 4 each. Run 209 entered none from the same round.
  - Of the launches, 55 of 1983 faulted the part in this run, 1 in 36 (2.8%), and 5 of 147 in run 209, 1 in 29 (3.4%). Thus a launch of run 209 has the higher chance to fault. Run 209 launched its round 147 times, and this run its smaller round 1983 times. The cross of each wide round took 706 s and 685 s in run 209, and 1.4 s and 1.5 s in this run.
- **Measured** why run 209 entered none, from the conferences and the accounts of both runs. The wide rounds of run 209 left 6034 questions blocked under the key rule. For 3830 of them the cross read nothing clear, because the vendor reads them illegal. For the other 2204 the cross admitted and the record blocked, each on the refusal `skipped 2 an instruction no form matches` in R from an earlier run. That refusal is of the gate's own rule, and R gives such a query as open, as the part never saw it.
  - The record's account in the conference admits only `skipped 5` and blocks every other censored query, against that rule. Run 209 then carried the 2204, and R took `skipped 5` for each. The rerun read that R, and its conference admitted 2024 of them.
- **Built.** The record's account in the admission conference follows the rule of R. It blocks an answer of the part and a query that the vendor blocked (`skipped 12`). It admits a query that the gate blocked under a rule of its own, as the part never saw it.
  - `overseer_check` holds it, 64 checks. Its R holds the question under rule 2, its pop blocks by the key rule, and its cross reads it clear. `chain_check.sh` passes.
- **Built.** A process that faults the part can corrupt its context before the fault shows. Thus the channel lets go of each answer that the process gave before the fault, and a new process carries those questions again. The faulted question keeps its refusal, and the list of the round leaves it out.
  - Each question keeps its place in the round, and thus its name on the gated list of the airlock. `scheduler_check` holds it with the `fault` carrier of the checks, 26 checks. `chain_check.sh` passes.
- **Built.** A ruled stop lets go of the same answers as a clean refusal does. Where a panic is on the line or ruled on, each answer before the faulted question takes the reason of the halt. R stores none of them.
  - `scheduler_check` holds it with the `fault_address` carrier, whose address cause leaves the conference no clean refusal ("fault stop"). `chain_check.sh` passes, 2185 checks.
- **Built.** A stage that reaches no part leaves its form as it was. `khw_round_reached` reads 1 where no question of the stage came back as no channel. The staged record keeps the form's phase and its place in the pass.
  - The turns read gives an unreached form its staged phase back, and a discovered form no run. The registers read reads no form with an unreached question.
  - `khw_forms_runless` puts each turned form with no run in the next turns pass. `halted_round_check` holds the reach on the `frame_halt` carrier, and `relation_check` holds the runless forms.
- **Measured** live (run 222, `learn turns`): 83 forms turn in 60444 queries, and no turned form has 0 runs. The 8 wide forms have 5 to 8 runs each.
- **Built.** The machine writer stores the runs of an answer only where its form is new, or where the form holds the encoding of the answer (`khw_form_store`). There it also takes the text of the answer. `naming_check` holds both.
- **Built.** A register field of a wide form goes in whole, with three settings: R6, R7 and the zero register. The part says which field holds a pair. `khw_register_fields` gives each field that holds a turned run. A run in no register field leaves the form. `relation_check` holds it.
  - Where no stored form has the shape of an answer, the answer takes the place of the form at its encoding and relation (`sass_machine_take_related`). `naming_check` holds it.
- **Measured** live (runs 227 and 228, `learn registers`): IMUL.WIDE.U32 R6, R6, R7 reads 16-23 answer, 24-31 first and 32-39 second. IMAD.WIDE.U32 R6, R6, R7, R6 adds 64-71 added. No guard run comes in.
  - `write krs` gives `form wide_mul_word_add to left right added = IMAD.WIDE.U32 {to}, {left}, {right}, {added}`.
  - The stick engine writes `wide_mul_word_add %w6 %r9 %r10 %w11` in kernel 0000. Its first word with no form is `parameter_load_wide`. 656 kernels stop there.

## The carrier as one job (Q1, the device half)

**The carrier holds one job for its process.** The process keeps its context, its device pool and its device stack from one question to the next. Thus its tessera job covers the process, and not a launch.
- The carrier declares 0 bytes. Its process holds what it needs before it submits, and its module loads are growth that the sweeps measure.
- The ledger refuses a job in the queue whose located bytes and rest are more than the device's measured capacity. The client gets the notice with the bytes needed and the room. The carrier notes both and exits 2.
- A job in the queue carries a sweep deadline. Each sweep reads every device again. Thus room that a process outside the ledger frees admits the job within one sweep.
- The budget weighs located plus declared bytes against the recorded peak. A job that declares 0 asks the ledger for nothing. Thus it is never over budget.

**The device stack is the program's.** `device_stack_bytes()` sets the stack of each device thread, and 0 reads as `PLATFORM_DEVICE_STACK_BYTES`, 64 KB. The carrier declares 2048 bytes: its question code makes no calls.

- **Built.** `test_refused` (three cases), `tessera_job_test` section 5, `tessera_frame_test` type 22 and `test_budget` "holding". `harness.py run daemon` passes, 43 checks.
- **Measured** on the RTX 3070: the ledger refuses at once a job that declares twice the device. It needs 17178558464 bytes, and the device can give 3617873920, after 1108 us.
- **Measured** by process (typeperf, the dedicated use of each process). A carrier at 64 KB of stack holds 4741 MiB of the part's 8192, and at 2048 bytes it holds 463 MiB. Three carriers fit at once.

## The run holds a question once

**A run is 1 GiB.** The rings take half, the places 32 MiB, and the records the rest. The run places no record past the room, and a run with one such record places no file.

**Each question goes in once.**
- The airlock's pop hands the cross the code alone, `<answers stem>.code`: the code after the carrier's safety word. The cross reads that code.
- The airlock's pop writes no `dry.txt`. Only the dry pass and the gate check write one.
- The channel passes `overseer.txt` only where the run lacks a lesson.
- The code and the cases of each question go into the run once a round. A carrier process after a fault reads the latest record of each name.

- **Built.** `overseer_check` holds the pop's code and the lessons passed once. `test_learn_files`, `test_pairs` and `test_cross` hold the pop's words. `chain_check.sh` passes, 2180 checks.
- **Measured** off run 211, which filled its 570 MB of records: the cubins 183.6 MB, `dry.txt` 127.0 MB, `overseer.txt` 107.4 MB. The questions are 7 percent of the run.
- **Measured** on the same 2232 questions, the cross's run holds 8.1 MB, and 12.1 MB with `dry.txt`. A question holds its code of 544 bytes twice, before and after the safety word, as the cross must read the second.

## The carrier follows the rounds

**The reader reads the run in order.** `qry_member_latest_named` takes the names of a round and sorts them once. It walks the schedule once, from its end back to a place, with a binary search for each record. The carrier reads its list's code and cases so, the teacher its answers, and the airlock its pop's answers.

**One carrier follows the rounds.** `orior_cubin_run --follow <list>` carries the latest list and appends `round_carried` with its clock line. Then it reads the run forward for the next list of the name.
- `round_end`, a fault, a panic, a single question, and the open and close of the channel each end the follower.
- The round's place is the list's own place plus 1. The follower's end has the limit of the last round that it carried.

**Standby carriers.** The teacher keeps 2 carriers on standby beside the follower (`RUN_STANDBY_COUNT`). After a fault, a called standby takes the round.
- `--standby <serial> <place>` opens the driver at its start, then waits for its call in the run. A standby that carries no round exits 3.
- A carrier that is no standby appends `QRY_CARRIER_OPENED` once its device and its job are its own. The teacher fills the standbys only after that record.
- The teacher ends the standbys before any new follower starts, and before a question runs alone in its own process.
- A standby submits with a wait of 1 s and no override. Where it finds no room, it ends and holds nothing.

**The faulted table is a file of the tree.** `src/cu/transpiler/lstar/protocol/table/sm_86.faulted.txt` holds each encoding that faulted the part. A live carrier refuses to start without `--faulted`. The carrier adds each new fault as a critical addition, and the run leaves the table to the tree.

**The likely faulters go last.** A round carries first each question whose probe's opcode class has no line in the faulted table. The class is the low 12 bits of the first word. The likely faulters follow as a second carried pass.

**The writer's pause is 1 ms.** On Windows the writer waits on a timer of high resolution, as the window's refresh timer does. The system's own sleep ends at the next step of its timer, 15.6 ms.

- **Built.** `scheduler_check` holds two rounds on one follower, the called standby after a fault, the close that ends the standbys and the faulters last, 44 checks. `qry_named_check` holds the reader, 11 checks. `qry_settled_check` holds 64 appends each with a settle, at a mean under 4 ms. `chain_check.sh` passes.
- **Measured** dry, the replay of 6055 questions: input 2.6 us and gate 0.53 ms a question, 1865 questions a second. A walk of the schedule for each name gives 10.2 ms and 5.7 ms, 63 a second.
- **Measured** by `qry_settled_check`: a mean settle of 1.579 ms, the slowest 1.812 ms. The system's sleep gives 15.704 ms.
- **Measured** live, `learn seed` with the standbys and the faulters last (seed_kept): the seed round of 1483 in 109.65 s, the rounds of 3744 in 116.36 s and 163.11 s. With the standbys alone, they take 148.77 s, 168.92 s and 257.31 s.
  - A fault costs one restart. The telemetry wait of about 1 s is a fence: the next process reads only later events. Thus the system's report of the fault must land first.
- **Measured** live, the airlock's conferences (`learn turns`): 0.77 ms a conference with the round's gather, against 2.5 ms with a walk of the run for each.

**The tool build reads dependencies.** Each compile writes `<object>.d` beside its object. An object is fresh where its `.d` exists and no file that it lists is newer. The device link runs only where a device object is newer than the cubin. `test_tools` holds it, 22 checks. A touch of one carrier header compiles 7 of 120 objects in 39 s, with no device link.

## The gate's cost

**The gate searches each table once sorted.** Each rule of the gate reads every instruction of each question. Thus each table that it reads is whole before the search, sorted once, and binary searched.
- `tables_class_of` searches the classes by layout and opcode in one persistent cell, at the count of the classes. A walk of the 1271 classes crosses about 10 MB for each instruction.
- The gated list and the admitted lessons are one record array each, sorted once and searched by halves (`verdicts.c`).
- `tables_set_read` compiles every condition and every mask once into postfix steps. The gate runs the steps and parses no text.
- `tables_values_legal` gives the legal values of a run of bits in one walk of the classes. The carrier takes the greatest legal stall from it.
- The admission gathers the conferences of a round in one read of the run (`overseer/overseer.c`), and not a walk of the run for each.

- **Built.** `tables_read_check` holds the opcode search, 83 checks. `gate_lists_check` holds the lists, 22 checks. `constant_check` holds the values equal to 16 judgments over the known answers of sm_86, 10168 encodings. `overseer_check` holds the round's gather, 75 checks.
- **Measured.** The gate over 2232 questions: 0.087 s with the opcode search, and 0.937 s with the walk.
- **Measured** by `gate_lists_check`, 150691 asks against 11306 encodings: the gated list 11147 us sorted and 363498 us walked, the admitted 10110 us and 358601 us.
- **Measured** over 86428 asks, the verdicts equal both ways: `tables_class_legal` 28665 us with the steps and 2372093 us with the parse. The gate takes 4469 ns an instruction, and 16029 ns with the parse.
- **Measured** by `overseer_check`, 192 admissions over 20000 records of other names: 9313 us gathered once a round, and 378611 us gathered for each.

## The tables read an encoding as the vendor does

**The cross reads no vendor tool in its path.** The cross prints each encoding from the vendor's tables as nvdisasm prints it (`tables/nvidia_print.c`). The FORMAT of the class gives the text. Each encoding prints as text, as silent, as illegal, or past the tables.
- The mask 0x96 judges an encoding by four parts: the decode, the fixed fields, the starred fields and the table rows. The vendor's nvdisasm reads no unused bit and no condition.
- Twelve classes print the head of their SIDL name and not their mnemonic: IADD32I prints IADD3, and LOP32I prints LOP3.LUT.
- A class whose properties mask its predicate prints no line for some values of its size field. Thus silence is the mask, and not the verdict.

**The cross holds the tables to the part's known answers at start.** The cross builds 4 variants of each class, and holds them against `build/vendor/nvidia/tables/sm_86_known.txt`. Each line must agree in kind, and a text line in guard, operation, registers, memory, control and addresses. A difference is exit 2, with a note that names the encoding and both answers. The file stays in `build/`, as its data is the vendor's.

**A live run needs the instruction set of the part.** Rules 13 and 14 of the gate and the greatest legal stall read `build/vendor/nvidia/tables/sm_86_instructions.txt`. Without that file, the two rules hold nothing back. Thus the carrier refuses a live run without it, exits 2, and names the command that pulls it: `imp protocol tables sm_86 --leave all`. A dry run goes on.
- **Built.** The carrier checks it before it opens the clock or the part (`cubin_safe_tables_read`).
- **Open.** No run without the file checked the refusal.

**The safety word keeps the probe legal.** The carrier's safety word sets the probe's stall. A stall of 15 reads illegal in many classes: SHF reads legal at stalls 1 to 11 only. Thus the carrier sets the greatest stall that the class reads legal (`cubin_stall_longest`). Rule 2 holds an instruction that no form matches to that stall. The cross's report prints the word that the cross judged.

- **Built.** `tables_read_check` holds four defects of the reader: a starred list, a starred number, a dotted name and a size list's constant. `constant_check` holds the stall, 21 checks. `chain_check.sh` passes.
- **Measured** against nvdisasm. Of 3675 probe encodings, 3675 agree, 70 illegal and 3605 legal. Of 10931 turned encodings, 10930 agree. In the one left, nvdisasm stops inside itself on an undefined table.
- **Measured.** 174672 instructions of every sm_86 cubin under `build/` read legal under mask 0x96. The judge reads 3675 encodings in 1.155 s on one thread. nvdisasm takes 381.89 s for them in a round.
- **Measured.** `imp protocol cross` takes 1.94 s, and 7.1 s with nvdisasm. Both give the same report.
- **Measured.** Of 1325 distinct probe words of run 239, 1099 read illegal as launched at stall 15, and 12 at the greatest legal stall. nvdisasm stops at the same 12.

## The device lets go before the pool

**The device closes before the host pool.** The device layer pins the 16 MiB stage from the host pool and maps it for the part. `platform_close` gives the whole pool back to the system after its hooks.
- `platform_device_driver_opened` places `platform_device_closed` as a close hook. The hook unregisters the stage and releases the primary context.
- A page that the system frees while the driver keeps it locked corrupts the list of physical pages. The host stops with bug check 0x4E, PFN_LIST_CORRUPT.
- `rank_sift.cu` unpins its pinned cell on every path, and then folds the result.

- **Built.** `platform_device_test` places a hook before the device opens. That hook runs after the device's, and requires an inactive primary context. It passes 18 checks and the close check.
- **Measured.** Every carrier process frees the pool at its exit. A seed round of 1808 s ran enough carrier processes to stop the host.

## The address flow

**A probe must not write a register that the code after it addresses through.** The cross reads the registers of each address bracket of the tail, and the registers that the probe writes. Where they meet, the cross blocks the probe.
- `msq_addresses_added` reads every register of a bracket, `R<n>` and `UR<n>`. A bank opens only at the whole word `c` or `C`: `desc[UR4][R4.64]` is an address.
- `msq_registers_encoded` reads the Rd, Rd2 and URd fields of the probe's own encoding through the tables. RZ and URZ are no write. Text cannot tell a predicate destination from a source.
- A uniform register has the place `MSQ_UNIFORM_FIRST`, 384, past R254 and its widest operand.
- The descriptor of a load or store is the pair that its Ra_URb, Ra_URc or Ra_URd field names. It counts only where the class has `e_desc` and bit 101 is on, as the printer shows it (`msq_descriptors_encoded`).

**A load or store at the probe stays in its thread's own memory.** The cross passes it only where each address register holds an address that the code before the probe set and used. A load stays inside the thread's case, and a store inside its record (`msq_access_bounded`).
- The access is of the probe's kind and space, with no guard. Each line before the probe then takes out what its encoding writes.
- The teacher writes the case's bytes, 32, and the record's, 16, after the launches of each list line.
- An offset that is no multiple of the access's size refuses.

**A constant read stays aligned.** Rule 13 of the gate blocks a constant read past its bank, and a read whose byte offset is no multiple of its size (`cubin_constant_unsafe`).

- **Built.** `address_check` holds the address flow and the bounds, 29 checks. `constant_check` holds rule 13, 32 checks. `chain_check.sh` passes.
- **Measured** live. A LOP3 that turns its destination to R5, the record pair, faults the part with an illegal address (run 254). The cross blocks it.
- **Measured** live. ULDC.64 UR4, c[0x0][0x119] and c[0x0][0x11a] write the kernel's memory descriptor at an odd offset, and fault the part misaligned (runs 257, 260, 272). The cross blocks the first two, and rule 13 blocks the third.
- **Measured** live (run 262, `learn turns`): every round runs, with no panic and no refusal of the part. 1020 blocks of the address flow name UR4.

## The memory seeds learned from the stick

**The stick's disassembly gives the memory fields.** The vendor's tables give no field position to the protocol: the protocol learns them. `seed_fields_learned` reads each memory class of the stick, its text against its encodings. A value's run lies where every instruction that names the value holds it.
- An offset run grows while each instruction holds its sign in the next bit.
- `orior_sass_listing_seeds --modifiers` writes the runs on the seed line: LDG 0x981 at (24,6) and (40,32), STG 0x986 at (24,5), STL 0x387 at (24,6) and (40,33), LDL 0x983 at (24,6) and (40,24).
- The teacher writes the case pair R2 for a load, and the record pair R4 for a store, with an offset inside the bound. A register field that holds a named bit is that operand's field whole.
- The wide store's first offset run takes 0, as the wide load's takes word 2.

**The probe's barriers.** The carrier gives the probe the assembler's barriers (`sass_control_safe`). A late operation sets write barrier 0, and a store read barrier 1. The class's name in the vendor's tables gives the operation.

**R keys a late probe apart.** `run_channel_identity` hashes one byte more, the write barrier, where the probe is a late operation. Thus R answers no late probe from a question that the part ran with no barrier.

- **Built.** `seeds_check` holds the learned runs, 18 checks. `relation_check` holds the store at offset 0, 87 checks. `constant_check` holds the barriers, 27 checks. `record_identity_check` holds the identity, 8 checks. `chain_check.sh` passes.
- **Measured** live, `learn seed` (runs 269 and 270). The wide frame round enters `STG.E.64 [R4.64], R6` as wide.store, and `LDG.E.64 R6, [R2.64+0x8]` twice as wide.load. The pass has no fault and no panic.
  - The cross refuses `LDG.E.128.CONSTANT R6, [R2.64+0x8]`: R6 is no multiple of 4, and 8 is no multiple of 16.
  - The frame round's 94 variants answer no frame relation.

## The register fields asked whole

**A register run is a whole field.** The registers pass sets each whole register field of a form, and never a part of one.
- A ladder form takes R0, R7 and the zero register in each field (Doug: "Query whole fields"). A wide form takes the low and the high register of the pair.
- A predicate form widens its register runs to their whole field after its read (`khw_register_runs_whole`).
- A classified form with a register run in part of a field goes into the registers pass again (`khw_forms_parted`).
- A wide frame form keeps its guard as a predicate with no place, and drops each other run with no setting.

**The pass asks a stored form again.** A ladder line of the machine file with a register run in part of a field takes a question at its own encoding (`khw_forms_kept_queried`).
- The form goes in at the relation and the encoding that the part answers, with the runs of its line.
- A line leaves the machine file where the part answers no relation, another relation, a frame, a wide relation or another encoding. The run holds those lines as `machine_left.txt`, and the final mode takes each out.

**The guarded read copies the combined predicate only.** The combined predicate is the predicate run with no place that a tied run follows. Only that run takes the bits of the tied form. Every other predicate run keeps the bits of the seed.

**A guarded read that answers none goes again with the not bit turned.** The not bit is the tied run of the form next to the combined predicate, bit 90 on ISETP. The form's bit goes into the seed. Where the part answers no relation, the seed goes once more with that bit turned (`khw_not_turned`), and the answer of the part settles the form.
- Thus the answer does not rest on which tied form comes first in the machine file. Each form takes one more question at most.
- A form with no tied run has no not bit (`KHW_NOT_NONE`), and goes once.
- The read of one form (`khw_relation_queried`) and the round of the discover (`khw_round_related`) both turn the bit. The round puts all the seeds that answered none into one more guarded round.

**A stored predicate form that answers copy answers no relation.** A copy is the plain read's answer where the probe writes no register. Thus a stored predicate line that answers a register relation does not enter the working set, and its line leaves (`khw_form_kept_answered`).

- **Built.** `relation_check` holds the fields, the stored forms, the joined seed, the not bit, the turned bit, the stored copy and the lines that leave, 114 checks. `naming_check` holds the text of the answer and the final mode's let-go, 49 checks. `chain_check.sh` passes.
- **Measured** live, `learn registers` (runs 276 to 283).
  - The wide store reads its address at 24-31 and its register at 32-39. The wide load reads its register at 16-23 and its address at 24-31. Its line prints `LD.E.64 R6, [R2.64], 0x1`.
  - Each classified ladder form reads 16-23, 24-31 and 32-39 whole. IMUL prints `IMUL R7, R0, R7`.
  - Nine ISETP lines read 24-31 and 32-39 whole. 0x000fc60003701970 answers at_max at 0x000fc60007f01970, and that line takes its place.
  - Before the turned read (run 282), the two four-register IADD takes answer no relation and leave. Eight predicate lines answer copy at their own encoding and leave. The machine file goes from 46 forms to 36.
  - With the turned read (run 283), from the same 46 forms and the same first tied form, 0x004fc80003f04070 with bit 90 off: the two IADD takes leave. 0x000fda0000704770 answers at_max at 0x000fda0007f04770, and 0x000fc60003701970 at 0x000fc60007f01970. Each answer takes the place of its line, and the eight predicate lines answer their own relation at their own encoding and stay. The machine file goes from 46 forms to 44. The vendor's table names 59 of the 67 forms that the part answers for. The pass asks 141 queries, and no question faults.

**Open.**
- The wide load's offset run is 43-44, and the store's is 43. The turns reach no lower bit, as an offset under 8 is no multiple of the size.
- The frame round's variants answer no frame relation in the runs after 253.
- The round's one cell for the conferences counts conferences past their bound, and the pool refuses it at 20774880 bytes (run 271). The admissions then read each conference from the run.

## The ruleset keeps a survivor's form

**A kept form is a survivor.** Where P6 does not separate the forms that write a word, `orior_krs_write` keeps the line that the ruleset gave the word before. It keeps the line only where a form of the run writes the same text (`krs_given_written`). Otherwise it writes the form of the fewest operands among the survivors, and says that no survivor writes the given form.

- **Built.** `frame_check` holds three cases, 89 checks. A form writes the given line. A given line has operands that the form does not write. A form leaves a place of the word unwritten. `chain_check.sh` passes.
- **Measured** on sm_86, `write krs` after run 283.
  - Before the fix, word_add keeps `IADD {to}, {left}, {right}, {lane_number}, {lane_number}`. The two forms of the run that write it are `IADD {2}, {0}, {1}` and `IADD {2}`. The assembler finds no form for `IADD R2, R8, R9, R0, R0`, and no kernel of the stick reads its index.
  - After the fix, word_add is `IADD {to}, {left}, {right}`. word_sub keeps `IADD {to}, -{right}, {left}`, as a form of the run writes it.
- **Measured**, `stick engine` after the fix. Kernel 0000 reads its index, its bound test and its exit, and writes the wide product with its sum. It stops at `parameter_load_wide`, which `sass.krs` does not write. 656 kernels stop there.

## The table's seed and the parameter's offset

**The table marks its seed.** `orior_sass_listing_seeds --table` writes its seed as `<low> <high> T`. The discover puts each seed with the mark into the wide frame round as it is, with no key of a stored load or store. Thus the round asks `LDC.64 R6, c[0x0][0x160]` as the parameter of the wide frame.

**LDC is late.** The load of a constant comes back after no fixed count of cycles, as a load of memory does. The list of late operations holds LDC. Thus its probe takes write barrier 0. ULDC stays fixed.

**A constant reads its offset through the assembler's field.** The composer of the machine file reads the offset from the constant field of the assembler, bit 40, 14 bits, in units of 4 (`sass_constant_offset_read`). Every constant run at the place of the first run is a part of that offset. Only a constant run at another place is the bank.

**A parameter prints a base and its place.** The launch gives the address of the cases at byte 0 of the parameters. It gives the count at byte 16 (`RUN_COUNT_PLACE`). wide.parameter answers the address, and frame.parameter the count. The composer prints the offset of a parameter form as `c[0x<bank>][0x<base>+0x<place>]`. The base is the offset less the byte place of the parameter. An offset below that place reads no parameter, and the form gets no text.

The base comes from the learned runs (Doug: "From the learned runs"), and no table of the vendor gives it.

- **Built.** `relation_check` holds the marked seed in the round, 118 checks. `record_identity_check` holds LDC.64 late and ULDC.64 fixed, 10 checks. `naming_check` holds the offset read through the field, the runs of one place as one offset, and both parameter texts, 50 checks. `chain_check.sh` passes.
- **Measured** live, `learn seed` (run 284), before LDC was late. The wide frame round enters no seed of the table.
- **Measured** live, `learn seed` with LDC late. The wide frame round asks 10 seeds, and enters `00005800ff067b82 000fc00000000a00` as wide.parameter.
- **Measured** live, `learn turns` (run 286). The fourth round panics on frame.load.1 (LDG) with bit 74 turned, `0000000402007981 03fe1e000c1e9d00`, and `sm_86.faulted.txt` holds it. A fault can corrupt the context before it shows. Thus the pass goes again. The second pass turns 311 forms in 156524 queries, with no panic.
- **Measured** live, `learn registers` (run 288). The machine file holds 47 forms. wide.parameter reads its register at 16-23, place 1, and its offset at 41, 43-44 and 46, place 0. Its line prints `LD.64 R6, c[0x3][0x0]`: the composer reads run 41 alone as the offset, and run 43-44 as the bank.
  - `write krs` gives `form parameter_load_wide to offset = LD.64 {to}, c[0x3][{offset}]`.
  - `stick engine`: kernel 0000 writes `parameter_load_wide %w11 0` and `wide_mul_word_add %w6 %r9 %r10 %w11`. It stops at `global_load_word`, which no form of `sm_86.krs` writes: `read &in[(4u*thread)+0u] -> stored, 0 forms, 64 bits`.
- **Measured** live, `learn registers` with the offset read through the field. The pass classifies 49 forms in 216 queries, and the machine file names 71 of the 79 forms that the part answers for. wide.parameter prints `LD.64 R6, c[0x0][0x160+0x0]`, and frame.parameter `MOV R1, c[0x0][0x160+0x10]`.
  - `write krs` gives `form parameter_load_wide to offset = LD.64 {to}, c[0x0][0x160+{offset}]`, with the base of `parameter_load_word`.
  - `stick engine`: 1016 kernels, 326 operations, 10 of them written by `sass.krs`. Kernel 0000 stops at `global_load_word` as before. `engine.tsv` names `wide_mul_word_add` in 656 rows, the last form that the kernel tried.

**Open.**
- The machine file names the parameter load LD.64, where the listing names it LDC.64. It names the wide load and store LD.E.64 and ST.E.64, where the listing names LDG.E.64 and STG.E.64.
- `global_load_word` has no form (the probe of LDG.E above).

## The listed loads stand apart

**The listing names the qualifier bits.** `orior_sass_listing_seeds --modifiers` learns the modifier bits of each operation key. They are the bits outside the named bits that every instruction of one operation holds alike, and that two operations hold apart. The memory line of a seed gains `<qualifier low> <qualifier high>`. For LDG (key 0x981), bit 73 tells E.64 and bit 79 tells CONSTANT.

**A qualifier run is a type of its own.** The teacher types it q (`KHW_TYPE_QUALIFIER`). A turn of a qualifier bit is another operation, and no turn of one form. The registers pass gives a qualifier run no setting, and the machine file prints no operand for it.

**The listed frame round.** The discover asks the kept frame load or store with the qualifier bits of each listed seed (`khw_frame_qualified_seeded`). A seed that answers a frame relation enters the working set with its qualifier runs. Thus `LDG.E` enters beside `LDG.E.CONSTANT`, the kept load with bit 79 clear.

**The address of a frame form comes from the listing.** The airlock admits a load only through registers that an earlier unguarded access of the same kind addresses (`msq_access_bounded`). The stick loads through the index register alone. Thus the gate holds the record probe of a load, and the registers pass reads no address field through the two probes. The seed line gives the address run, `<addr first> <addr bits>`.

The discover puts the register field of the address into each frame load or store of the working set with the key of the seed. The field goes at its place as the address (`khw_frame_address_listed`). A void form that gains its address goes back to turned (Doug: "From the listing's run"). The airlock never gets the probe that it gates.
- The turns keep an address run as they keep a qualifier run. A turned bit inside it joins no other run.
- A frame form with its address queries nothing in the first stage of the registers pass. The second stage keeps the address run.
- A discovered form takes the place of nothing. A turned form with only qualifier and address runs goes into each turns pass again (`khw_forms_runless`).

- **Built.** `standing_check` holds the kept address run, an address run that the form holds already, and the discovered form, 39 checks. `relation_check` holds the listed address of a load and of a store, and a form that holds one already. It also holds a ladder form and the turned form with the address alone, 124 checks. `seeds_check` holds the qualifier masks, 27 checks. `chain_check.sh` passes.
- **Measured** live, before the listed address. `learn seed` (run 290): the listed frame round asks 8 seeds and enters `0000000402077981 000ea8000c1e1900`. `learn turns` (run 291) turns 92 forms. `learn registers` (run 292) classifies 88, and both frame loads end void: no run is at the address place.
- **Measured** live, with the listed address. `learn seed` (run 293): 4 frame loads and stores of the working set take the address run of the listing. `learn turns` (run 294) turns 56 forms in 27735 queries. One question faults, `0000000402007981 03fe1e000c1e9d00`, the load with bit 74 turned. The carrier lets go of each answer of that process, and asks those questions again in a new process. `learn registers` (run 295) classifies 78 forms in 378 queries.
  - The machine file names 101 of the 109 forms that the part answers for. It holds `LD.E.CONSTANT R1, [R2.64], 0x0, R0` (…9900) and `LD.E R1, [R2.64], 0x0, R0` (…1900), each with its address at 24-31, place 0.
  - The load at offset 4, `0000040402077981 000ea2000c1e9900`, stays void. The turns find no run of its destination. It is an encoding of the LD.E.CONSTANT form, which the registers pass classifies.
  - `write krs` gives `global_load_constant_word = LD.E.CONSTANT {to}, [{address}.64], {offset}, {lane_number}` and `global_load_word = LD.E {to}, [{address}.64], {offset}, {lane_number}`.
  - `stick engine`: 1016 kernels, 326 operations, 10 of them written by `sass.krs`. Kernel 0000 writes `global_load_word %r12 %w6 0` and `global_load_word %r16 %w13 0`. It stops at `word_from_signed_byte`, which `sass.krs` does not write: `no reading of (signedchar)(a@word+b@word)`.

**Open.**
- The cross-block write read through `LDG.E` and through `LDG.E.CONSTANT` over a range of delays, with the rate of stale reads at each delay.
- `word_from_signed_byte` has no form in `sass.krs`.

## A register goes into its field whole

**The assembler refuses a register that its run does not hold.** `sass_assemble` writes a register into its run only where every bit of its number fits the run. That holds for a register, a predicate, the register of an address and a uniform register. Otherwise it refuses the text and names the operand and the run. A cut number names another register than the text.
- The composition of the stale question assembles its text through the forms of `sm_86.krs`. Before the refusal, `S2R R10, R37` read back as `S2R R0`, `MOV R11` as `MOV R1`, and `LD.E R13` and `LD.E.CONSTANT R13` as `R1`. The frame forms of the machine file hold their destinations in parts of the field: `S2R` and `MOV` at 18-18, the two loads at 16-16 and 18-18.

**A frame form's register fields go whole before the second stage.** The registers pass reads the address of a frame form in its first stage. As the second stage starts, each register field of the form (`khw_register_fields`) becomes one register run with no place (`khw_frame_fields_read`). A field that holds an address, a predicate or an immediate run keeps its runs. The second stage then writes R0 and R7 into the whole field, as it does for a ladder form. It reads the place of each field from the answers.
- A classified frame form with a register run in part of a field goes into the registers pass again (`khw_forms_parted`).

**The registers pass asks a stored frame line again.** The frame round answers no place. Thus the frame forms of `S2R` and `MOV` stand in the machine file alone, and the working set holds none of them. The registers pass takes a stored frame line where a register run sits inside a register field and is not the whole field (`khw_form_kept_asked`).

It asks the frame relation of its encoding in a round of its own (`khw_frame_relation_queried`). The round asks the question of nothing, then the encoding at the probe place over the frame cases. Where the part answers the same frame relation, the form goes into the working set with the runs of its line. The second stage then reads its fields whole. Where the part answers another relation, the line leaves.
- A stored frame line keeps the guard of no operand as a register run with a place. No register field holds it. `EXIT` has two such runs, at 12-15 and 87-90. The pass must not ask it: it answers no frame relation in a round of its own, and its line would leave. The ladder lines keep the wider rule, where a register run outside every field counts too, as the wide store's register at bit 15 does.

- **Built.** `assemble_check` holds a round trip of a ladder form and of a frame form, and the refusal of `S2R R10` against a one-bit run, 4 checks. `relation_check` holds the frame load's destination and lane register whole, with its address, guard and offset kept. It holds the settings of a whole field and a form of no frame. It holds the stored `S2R` block line asked, kept on its own relation and left on another, the whole line not asked, and `EXIT` not asked, 132 checks. `chain_check.sh` passes.
- **Measured.** `learn seed`, `learn turns` and `learn registers`, live, exit 0 with no fault. The seed asks 20837 queries and the frame round answers 0 places of 94 variants. The registers pass classifies 54 forms in 240 queries. Every frame form of `sm_86.khw` holds its destination whole at 16-23: `S2R R7, R37`, `S2R R7`, `MOV R7, 0x20`, `MOV R7, c[0x0][0x0]`, `MOV R7, c[0x0][0x160+0x10]`, `LD.E R7, [R2.64], 0x0, R0`, `LD.E.CONSTANT R7, [R2.64], 0x0, R0`, and `ST.E [R4.64], R7, 0x1` at 32-39. The line of `EXIT` stays.
- **Open.** The frame round answers no place until the register pass classifies the position's own form. In the next discover, 6 places answer (the stored line and the later answer).

## The compares of the stick

**The stale pass needs a register past.** The gate holds a question under rule 6 where the part's `.ksc` has no `run answers <past> register past` row. `pairs past` writes that row from the chains of the stick, and a chain needs a kernel that the stick engine writes whole. Each kernel of the stick compares the thread with the count before it reads. Thus the teacher learns the compare forms first (Doug: "Learn compares first").

**A copy of a key that writes a predicate is no relation.** The guarded read of a compare answers none, and the relation query then answers copy. The relation query keeps no copy where the kept machine file holds a form of the same key (`khw_answer_predicate_kept`). The rule applies where that form has a predicate run at the place of the answer. A guarded read that answers none for such a form settles no relation (Doug: "Refuse copy at the source"). The working set lets go of each copy form of such a key (`khw_forms_copies_let_go`).

**A trial of the stick engine reads back as written.** The engine tries the output of an expression as a register first, then as a flag. A form whose run of two bits the machine file types as a register assembles a register name that the part reads as another instruction. `ISETP.LE.U32.AND R8, R9, R2, PT` assembles, and reads back as `ISETP.LE.AND R8, R9, R0, PT`. `@R4 EXIT` reads back as `@P4 EXIT`.

The engine counts a trial as assembled only where each encoding reads back through `sass_encoding_read`. The read back must give the guard and the operation written (Doug: "Read back the trial"). An operand reads back in its own notation and the engine lets it differ: `MOV R2, 4` reads `MOV R2, 0x4`, and `S2R R3, R37` reads `S2R R3, R2`.

- **Built.** `relation_check` holds the predicate key of a kept form, and a copy settled with a predicate and without. It holds the working set's let go of a copy, a copy of another key and a ladder form. `chain_check.sh` passes, 2460 checks.
- **Measured.** `learn registers`, live, exit 0 with no fault. The working set lets go of 430 copy forms and puts 5 forms with partial register runs in whole. The pass classifies 59 forms in 259 queries. `write krs` writes `test_word_eq`, `ne`, `lt`, `le`, `gt` and `ge` as `ISETP` forms.
- **Measured.** The stick engine with the read back writes 4 of 1016 kernels (0.4%) whole, at 20 instructions each. Kernel 0272 writes `ISETP.LE.U32.AND R3, R2, P0, PT` and `@P0 EXIT`. Each other kernel stops at a reading that `cu.krs` does not give. Of the 1012:
  - a value of type float, 207 (20.5%), or double, 191 (18.9%);
  - a cast to `unsigned long long`, 199 (19.7%), and to `unsigned short`, `unsigned char`, `signed char` and `short`, 38 each (3.8% each);
  - another reading of `cu.krs`, 119 (11.8%); a call or an element, 92 (9.1%); a statement that nothing reads, 34 (3.4%); a name, 15 (1.5%);
  - a value of type long, `wide_from_word_if` and `exit_if`, 1 each.
- **Open.** The readings of `cu.krs`: the casts, float and double, and calls. `S2R R2` in kernel 0272 has no source operand, the read of `thread_idx_x`.

## The part answers which loads come back late

**A load with no write barrier faults the chain.** `pairs past` put chain 0272 to the part at 12 registers. The part faulted with `CUDA_ERROR_ILLEGAL_ADDRESS`. `LD.64` set no write barrier, and `IMAD.WIDE.U32` read its result before it was back. Thus the `LDG` after it read through an address that no case gave.

**The teacher asks whether a load is late.** `learn late` composes a question of its own (`late_pass.c`), and the part answers it (Doug: "Ask the part"). R0 holds 1, then `LD.64 R0, c[0x0][0x160+0x0]` loads the address of the cases into R0 and R1. A word operation reads R0 as data, never as an address, at the longest stall and with no barrier. The store writes that word to the cases. Where the part's word is 1, the read came before the load was back, and the operation is late.

The question names R0 to R11 under 12 registers, the shape that `pairs past` ran.

**The machine reads the part's answer.** `sm_86.ksc` keeps the answer as `run answers <reads> late <operation> <late reads>`. `sass_machine_read` takes each such row (`sass_late_answer_read`), and the schedule gives the operation as late. `sass_control_safe` then sets write barrier 0 on it. The gate refuses a late result with no write barrier as `CUBIN_SAFE_LATE`, after its barrier rule. Rule 6 stays as it is.

- **Built.** `cubin_safe_check` holds an `LD.64` with no write barrier and not answered late as safe. It holds the same `LD.64` answered late as late, and with write barrier 0 as safe. The cases set the late answers of their own and give the answers of the machine file back after them.
- **Measured** live, `learn late`. The part refused a question that named R20:R21 under 22 registers with `CUDA_ERROR_ILLEGAL_INSTRUCTION`. The listener read Xid 13, an out of range register, at offset 0x60 of the code, the place of the load. The part answered the question with R0 to R11 under 12 registers twice alike: `LD.64` is late, 256 of 256 reads before the load was back. `--leave all` wrote `run answers 00000100 late LD.64 00000100`.
- **Measured** live, `stick engine` and `pairs stick` with `LD.64` late. Chain 0272 sets write barrier 0 on `LD.64` at place 12, and `IMAD.WIDE.U32` at place 13 waits on it.
- **Measured** live, `pairs past --leave all`. Chains 0272, 0273 and 0411 name R10 and answer alike at 12 registers: a code reaches 2 past the highest register that it names, over 6 queries, with no fault. `sm_86.ksc` gains `run answers 00000002 register past`.
- **Read.** The gate's walk ends at the unguarded `EXIT`, because no place after it runs. A branch past that `EXIT` is a control transfer. Rule 6 reads each register that a code names against the reach of the count that the code declares (`ksc_reach_covers`).

## The reach of each count

**One reach does not hold at every count.** The stale question named R21 under 23 registers. The row of one reach, 2 past at 12 registers, admitted it. The part refused it with `CUDA_ERROR_ILLEGAL_INSTRUCTION`, and the listener read Xid 13, an out of range register. Thus the part answers the reach of each declared count, and the tables keep it by count.

**The rows keep the count.** `sm_86.ksc` keeps `run answers <past> register past <count>`, with the count in decimal. `ksc_reach_read` reads the rows into a table of 256 counts (`KscReach`). Rule 6 reads the reach of the count that the kernel declares. A count answers a register where the register and the reach of the count are not more than the count (`ksc_reach_covers`).

The airlock puts a register hold again at the smallest answered count that covers the register. The stale pass takes its count the same way (`run_channel_registers_reaching`).

**The engine writes a set of chains at each first register.** The stick engine writes each whole kernel again with its first register at 2 to 244, into `<number>.first_<FFF>`. `pairs past` walks the named register of each set down from the count, until every chain answers alike. The reach of the count is the count less the highest register named (Doug: "Walk every count").

**A fault that the parties read as the question's code does not stop the run.** At 16 registers, a chain that named R12 faulted. The proctor read the instruction, and the listener read a register. The conference reached no consensus, and the line stopped the run. Counts 16 to 255 stayed unasked.

The line now carries on past a fault where the carrier ended clean. Each cause that a party reads must be the instruction or a register that the question named (`code_own`). The parties need not agree on the clause (Doug: "Line rule"). Every other decision stops the run as before.

- **Built.** `scheduler_check` holds a clean refusal that the proctor reads as the instruction and the listener as a register. The line closes and the run goes on, 45 checks. With the rule of one agreed instruction cause, the same check fails. `ksc_check` holds the reach rows by count, 23 checks. `chain_check.sh` passes.
- **Measured** live, `stick engine`: 2893 sets of chains at first registers. `pairs stick` exits 0.
- **Measured** live, `pairs past --leave all`, with the line rule. 244 counts, 12 to 255, answer alike over 1091 queries. The carriers take 237 faults as clean refusals, and no fault stops the run.
  - Counts 12 to 15: an even count reaches 2 past, an odd count 3.
  - Counts 16 to 255: an even count reaches 4 past, an odd count 5. The highest register that a chain names at count C is C less 4 at an even count, C less 5 at an odd one.
  - `sm_86.ksc` gains 244 rows, and the row with no count leaves.
- **Measured** live, `learn stale --leave none`, then `--leave all`. Each stale question declares 26 registers, the smallest answered count that covers R21. The part answers each question with no fault.

**The chains of pairs past name R10 at the least.** Each chain at its first register 2 names R10, and so pairs past asks no count below 12.

**The reach pass composes the smallest code that stores** (Doug: "Composed reach question"). `learn reach` composes the code from the ruleset (`reach_pass.c`). The code runs one block of 32 threads. R0 takes the index of the thread, and R2 and R3 take the address of its record. A word goes in R(n), R0 copies it, and the store writes R0 and R1. Thus the code names R0 to R3 and R(n), and no other register.

The pass asks each count below the least count that the `.ksc` answers. At each count it walks n down from one less than the count. The first n where every thread stores the word is the highest register that the count reaches. Each count is a question of its own, `register past <count>`. Thus pairs past now replaces only the rows of the counts that it walks (`past_rows_written`).

- **Built.** `ksc_check` holds that the question of count 1 lets go its own row and keeps the rows of counts 12 and 13, 26 checks. `chain_check.sh` passes.
- **Measured** live, `learn reach --leave none`, then `--leave all`. Counts 4 to 11 each answer at the first question, over 8 queries with no fault. At each count d, a code that names R(d − 1) stores the word in 32 threads of 32. Thus each count reaches 1 past. `sm_86.ksc` gains 8 rows, and its 244 rows of counts 12 to 255 stay.
- **Open.** Counts 1 to 3 have no answer. The smallest code that stores names R3.
- **Open.** `learn reach` has not asked counts 12 and above. There, pairs past answers 2 to 5 past. The highest register of each of its sets is even, and the reach pass walks n one register at a time.
- **Measured** live, `pairs past --leave none`. The walk asks count 11, and the cross holds its chains off the part at byte 2304. Thus the walk has no answer at count 11.
- **Built.** A count with no answer of the walk keeps its rows (`past_rows_written`). Thus the row of `learn reach` at count 11 stays. `ksc_check` holds it.
- **Measured** live, `pairs past --leave none`. Each count is a question of its own, and each put writes a who line before its row. `sm_86.ksc` grew by 242 who lines, 8953 bytes.
- **Built.** The writer of a k-file drops a who line that names the who in force (`kfile_lines_who_tidied`). Thus the 244 rows of pairs past stand under one who line.

## The first read keeps the old word

**A question of two reads does not show the delay.** A thread of the stale question reads the word of the other block, waits the links, then reads it again. Only the second read counts. At each count of links, 0 to 2048, one block read 32 stale of 32. A block is 32 threads. Thus the stale reads were one whole block.

**The pass asks a question of one read too** (Doug: "Add a one-read form"). That question has no read before the links. The pass asks each load at each count with one read and with two. The row keeps the shape and the stale reads of each block: `run answers <stale> stale <load> <links> <reads> <first> <stale 0> <stale 1>`. `<first>` is 1 for two reads and 0 for one read.

- **Built.** `stale_pass.c` composes both shapes from the same texts. `chain_check.sh` passes, and `stale_check` holds the texts as before.
- **Measured** live, `learn stale --leave none`, then `--leave all`. The part answers 52 questions of 52 in each run, with no fault.
  - One read, both loads: from 4 links to 2048, no read is stale in either run.
  - One read, at 0 to 2 links: `LD.E.CONSTANT` reads 32 of 64 stale in both runs. `LD.E` reads 32 of 64 stale, but 0 of 64 at 0 links in the second run. The stale block is block 0 or block 1 from one question to the next.
  - Two reads, both loads: 32 of 64 stale at each count in both runs, but one. `LD.E` at 1024 links reads 0 of 64 in the first run. The stale block is block 0, but `LD.E` at 512 links reads block 1 in the first run.
  - `--leave all` writes 52 rows to `sm_86.ksc`.
- **Built.** The pass asks each count of links from 0 to 4, then doubles the count (`KHW_STALE_STEPS`). `chain_check.sh` passes.
- **Measured** live, `learn stale --leave none`, then `--leave all`, with the counts 0 to 4. The part answers 56 questions of 56 in each run, with no fault.
  - One read, both loads: 32 of 64 stale at 0, 1 and 2 links, and 0 of 64 from 3 links to 2048, in both runs.
  - Two reads, both loads: 32 of 64 stale at each count in both runs.
  - `--leave all` writes 56 rows to `sm_86.ksc`.
- **Read.** The other block's store reaches a load after more than 2 links and not more than 3. `LD.E` and `LD.E.CONSTANT` have the same bound. After a first read, the second read gets the old word at each delay to 2048 links, through either load. Thus a load that reads a line again in the same block gets the copy of the first read.

## The part answers a branch

**The airlock passes one shape of branch.** The branch has no guard and sets no barrier. It goes forward, by a multiple of 16, to a place inside the code. Such a branch cannot loop and cannot leave the code. Every other branch stays blocked as `CUBIN_SAFE_CONTROL`.

The distance of `BRA` is a signed count of 4-byte steps from the place after the branch, at bits 34 to 81. Bits 32 and 33 belong to the operation.

**The teacher asks the part** (Doug: "We should really ask the part whenever we can"). `learn branch` composes a whole code of its own (`branch_pass.c`). R0 takes 2, then the branch comes. The place after the branch sets R0 to 3. Each thread stores R0.

The branch word is the self branch of the `measuring_stick` with the distance set. The pass asks the distance 0 and the distance over the place after the branch, 16 bytes. The row is `run answers <taken> branch <distance> <reads>`, where `<taken>` counts the reads of 2.

**The machine reads the part's answer.** Where both answers are as the `measuring_stick` says, the pass puts the form `BRA` with relation `frame.branch` in the working set. The final mode writes it to `sm_86.khw`. The form is the branch word at distance 0, at the safe schedule. Its one run is the distance, bits 34 to 81, the first operand.

`cubin_branch_reference` and `check_branch` read a branch against that form. Where the machine has none, they read it against the self branch of the `measuring_stick`. The frame round does not ask the branch (`FRAME_ROUND_RELATIONS`).

- **Built.** `frame_relation_check` holds nine relations, the eight of the frame round before the branch, and the place of the distance, 17 checks. `naming_check` holds the text `BRA 0x0`, the stored relation and the run, 52 checks. `chain_check.sh` passes, 2488 checks.
- **Measured** dry, `learn dry 1 --leave none`. The run exits 0, and the tree keeps its files.
- **Measured** live, `learn branch --leave none`, then `--leave all`. In each run the part answers 2 questions of 2, with no fault.
  - At distance 0, 0 of 256 reads go over the place after the branch.
  - At distance 16, 256 of 256 reads go over it.
  - `--leave all` writes `form BRA immediate 0x0000000000007947 0x03ffde0003800000 0:34-81:0 frame.branch 0 BRA 0x0` to `sm_86.khw`, and 2 rows to `sm_86.ksc`.
- **Measured** `cubin_safe` on that machine file, 42 checks, 0 failed.
  - The branch to the next place and the branch over one place are safe.
  - The self branch, the guarded branch, the branch back, the branch past the `EXIT` and the branch past the code are control transfers.
  - The gate refuses the branch with write barrier 0 at its barrier.
- **Built.** The distance field has one home, `branch_field.c`. The assembler, the vendor's writer, the teacher and the gate read it through `sass_branch_run` and `sass_branch_distance`. `khw_text_composed` prints the distance as its signed count of bytes, as the assembler reads it.
- **Measured** `naming_check`, 54 checks, 0 failed. The self branch of the `measuring_stick` prints `BRA -0x10`, and a distance of 16 steps prints `BRA 0x40`. `chain_check.sh` passes, and `cubin_safe` holds 42 checks, 0 failed.

## A form that reads the free register goes again

**The kernel of the teacher does not write R6.** A form that reads R6, with a text that names no R6, answers from what an earlier thread left there. The form `0x0800000700067210 0x000fc8000791e106` is one. It is an add, its answer is the carry, and R6 is its third source. It answers `ladder.at_max` only where R6 holds the right word.

**The teacher asks such a form twice.** The second question loads the first word of the case into R6 also. The load goes after the first load, and the probe goes one place on. Where the answer changes, the form keeps no relation, and its line leaves the machine file (`khw_free_apart`).

- **Built.** `relation_check` holds the arranged kernel, the form that goes again, and the answers that take its relation, 145 checks. `stale_check` holds 18 checks.
- **Measured** live, `learn registers --leave all`. The part answers no relation for `0x0800000700067210 0x000fc8000791e106` with R6 loaded, and its line leaves `sm_86.khw`.

## The stored line and the later answer

**The place of the answer answers the relation too.** A register run is the destination where one of its two settings leaves the word of the answer unwritten. That alone is not enough: a third source can give the same word. In `-R0 + R7 + RZ`, the run of the third source set to R0 gives it. Thus the other setting must also give the answer of the relation (`registers_read.c`).

**The special register goes whole.** The turns show only the bits whose turn the vendor's reader lets through. Thus the run of the special register can end before its field does. A lane or a block form takes the whole field of 8 bits (`khw_special_register_whole`).

**The later answer stays.** Two forms of one relation can print one shape. The form that the part answered last stays in the machine file, and the earlier one leaves (`sass_machine_take_related`).

**A stored line reads back with its guard and its qualifiers.** A run that prints no operand is a guard, a qualifier or a flag. Its place, the guard field of the `.ksc` and its count of bits tell which (`forms_unprinted_type`). Without this, the composed questions of `stale`, `late` and `branch` do not assemble, and the passes ask nothing.

**A void form hides no stored form.** Only a classified form of the working set takes the place of a stored form at its encoding (`khw_kept_forms_named`).

- **Built.** `chain_check.sh` passes the checks of these rules: `relation_check` 149, `round_related_check` 31, `stale_check` 18 and `assemble_check` 12, 0 failed.
- **Measured** live, two rounds of `learn discover`, `turns` and `registers`, from an empty working set, with no fault.
  - The first round seeds the kernel's form. Its passes ask 3, 96 and 13 queries, and classify 1 form.
  - In the second round, 6 places answer a frame relation, and the discover widens 6 forms. Its passes ask 170, 754 and 120 queries, and classify 6 forms.
  - `sm_86.khw` names the add as `IADD3 R7, R0, R7, RZ`, the takes as `IADD3 R7, -R0, R7, RZ` and `IADD3 R7, R0, -R7, RZ`, and `S2R` with `R33` for the lane and `R37` for the block.
  - `write krs` gives `word_add` as `IADD3 {to}, {left}, {right}, RZ`, and `thread_idx_x` as `S2R {to}, R33`.
- **Measured** live, `learn stale`, `late`, `branch` and `reach`, each `--leave all`, with no fault.
  - `stale`: 56 questions of 56 answer. One read is stale at 0, 1 and 2 links, and fresh from 3 links on. Two reads are stale at each count.
  - `branch`: 0 of 256 reads go over the place at distance 0, and 256 of 256 at distance 16.
  - `late` and `reach` ask nothing new. The `.ksc` holds the answer of `LD.64` and of each count from 4.
- **Open.** `MOV R7, 0x20` ends void in the working set. The gather of the runs cuts its 32-bit immediate at bit 39 (`khw_runs_gathered`), as the read barrier's field lies inside the immediate's. The stored line stays.
- **Open.** `LD.E.CONSTANT` ends void: the pass finds no address in it. Nothing gives the cause yet. The stored line stays.

## The leave step reads the files of the run

**The writer places each file that the run filed.** At the end of a run, the writer places each record whose name is a file of the tree (`qry_name_file`). A step need not name the file. Thus a file that no step named reached the tree with no diff and no answer. A run of pairs past wrote `sm_86.krf` that way.

**The leave step reads the records of the run** (Doug: "Leave walks every filed file"). `settle.c` first settles the files that the steps name. It then reads each record of the run, and takes each file that the writer places (`qry_record_file`). It sorts the names once, and settles each name that no step named. A file that differs from the tree shows and takes the answer in force.

- **Built.** `test_settle` holds a run of six files, and no step names the last three. The fourth shows, takes `all` after `all`, and goes back as the tree has it under `none`. `test_leaves` holds the diff, 8 tests. `chain_check.sh` passes.
- **Measured** live, `pairs past --leave none`. The run filed 1848 records. `who.tsv` and the 726 `.bin` copies of the stick engine are files that no step names. Each is the same as the tree, and none shows. `sm_86.ksc` shows, and the tree keeps it.

**A refused file goes back through a let-go.** A record `-<name>` with an empty blob (`QRY_LET_GO`) ends what the run holds of the file. After it, the file is the disk's file, and an addition goes after the disk's file. The writer places no file where no addition follows the let-go. The leave step lets each refused file go. Thus a refused file that the tree does not have gets no place.

A file that the tree does not have is never the same as one that the run leaves. Thus an empty file of the run shows and takes the answer.

- **Built.** `test_settle`, 11 tests: the fifth file is one that the tree does not have, and the run holds no file of it after `none`. The writer places none. The sixth file is empty, and under `none` the writer places none.
- **Built.** `qry_files_check` holds 30 checks in the run and 10 after it. A let-go after a whole write leaves no file. A let-go and then an addition give the disk's file and the addition.

**The leave step keeps each file that the run holds.** A record of each kind holds a file of the run: a whole write, a stream (`@`), an addition (`+`) and a let-go (`-`). `qry_member_file_held` reads the records of the file from the end back, and stops at a whole write or a let-go. Where the run holds a record of the file, `query_writer_leave` files nothing. Else it files the file as the tree has it.

- **Built.** `qry_files_check` holds 35 checks in the run and 11 after it. A file of a stream and a file of additions alone are files that the run holds. A file that the run never took is none. `test_writer` holds the leave, 23 tests. `chain_check.sh` passes.
