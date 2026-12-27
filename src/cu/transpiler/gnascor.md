# gnascor

**Purpose:** The semantic relational language of the compiler, part by part. The parts are:
- the file types that it reads and writes;
- the coherence state that it computes in place of mechanical operations;
- the query protocol with which it asks a host;
- the mnemonics that a branch pair resolves to, and the state physics that those mnemonics obey;
- the transpiler mnemonics that name its forms.

**Scope:** `src/cu/transpiler`. The language and its two faces, `.g` high order and `.gsm` assembly. What a derivation makes instead of a writer lives in the engine plan, [../../engine_plan.md](../../engine_plan.md). Finished work lives in the engine table, [../../../theory/workbooks/engine/engine_table.md](../../../theory/workbooks/engine/engine_table.md). The query protocol is in both. Its form is the derivation loop that the plan lacks, and its physics is here.

**Status:** Draft. Each table below is firm enough to write against, and nothing in it ran yet.

## File types

The eight k-file types and the two compiler faces. Doug names these; do not add one.

**Coherence.**

| suffix | name | holds |
|---|---|---|
| `.ksc` | Kolmogorov system classification | what the system said: its classes and its folds |
| `.krs` | Kolmogorov information ruleset | the coherence rules |
| `.klq` | Kolmogorov language query | the questions put across languages and what came back |
| `.klm` | Kolmogorov language map | a language's forms keyed to the operations it answered for |
| `.kqr` | Kolmogorov query record | every ask put to a member and what came back, then the paths read off them |
| `.khw` | Kolmogorov hardware | the part's instructions as the part answered them: each form, its encoding and its operands' fields |

**Data.**

| suffix | name | holds |
|---|---|---|
| `.kcr` | Kolmogorov information crystal | information at or near its Kolmogorov complexity |
| `.knf` | Kolmogorov noise floor | a measured noise floor |
| `.kcs` | Kolmogorov information construction set | what reconstructs information |

**Host ruleset.**

| suffix | name | holds |
|---|---|---|
| `.kdm` | Kolmogorov device map | the hardware map |

**Compiler semantics.**

| suffix | name | holds |
|---|---|---|
| `.g` | gnascor high order language | semantic plain language, plus the shortcut operators |
| `.gsm` | gnascor assembly language | the same program with the switch thrown |

**The name of a file is `<concept or thing>.<filetype>`.** The stem is the concept or thing, and the suffix is its type. `sass.krs` is how to write SASS and `sm_86.krs` is the ops ruleset for sm_86, grouped with `sm_86.kdm`; `sass.ksc`, `ptx.ksc` and `avx.ksc` follow the same pattern.

Files with one stem are the set of one member, whatever the stem happens to be. `pair.kdm` and `pair.knf` are a pair's map and that map's floor. `set.kcr`, `set.kcs` and `set.knf` are one set's crystal, the set that reconstructs it, and its floor. Nothing outside the filename binds them. No member has to carry each face: a member holds as many as it has answers for.

A floor is conceptual and not a fixed quantity. That leaves its definition open to `L*`, and lets each member carry the floor that its own set needs. Thus the floors of two members are not comparable by default. That is correct for the fingerprint of one member. Check it before you quote a number across two.

**`.kdm` grows to whatever specificity a part needs.** It holds as many answers as it has: a general answer block, and under it a map that is optimal on one device alone. A driver written by hand is general worst case, because a person writes it once and cannot write one per device. Nobody writes these. Thus a specific map costs nothing to keep, and the general block stays as the fallback for a part with no map yet.

**`.kqr` is the query record.** It holds the asks put to a member, and the paths read off them. That is each probe and what came back, with costs, refusals and censored samples each marked. Then the best path per problem over those same asks. It takes the stem of the rest of the set. That face, `.kdm` and `.knf` under one stem are the coherence map of a member, and fingerprint it exactly.

It carries the general and specific split of `.kdm`. A generic block is good for any member of a class. A specific block holds the best combination available for one section of one member. With the asks beside the paths, the fingerprint is independent of `.kdm`, and not a cache of it. A refused or censored probe appears nowhere in a table of chain costs, and it separates two parts that cost the same.

The high order face writes `a equals something; b equals something; evaluate a is identical to b`, and the shortcut face writes `a=0;b=1; x = a==b`. Both are a true or false answer, and both compile to 2 reads, 1 target and 1 store whatever the language underneath. The two are the same assembly. The reason to keep them apart is enforcement. A block declares its face, and no statement mixes them mid-sentence without an explicit flag, `__gsm__(//code)__gsm__`. A semantic conditional is legal, a gsm semantic conditional is legal, and the switch exists because it gets turned.

## Information is coherence

The principle behind the rest of this, and the reason why the file types carry Kolmogorov's name.

A description at or near its Kolmogorov complexity has no redundancy left in it. Each bit of it carries, and the rest predicts nothing in it. A system at coherence has the same property from the other side. Its parts agree, no part spends to contradict another, and the friction between them is at its floor. Noise costs and carries nothing. Information aligns and carries.

So compression and coherence are one measurement read from two directions, and the language measures the one it can actually put a number on. Friction is observable in every system that exists, in time, compute and latency. A shortest description is not. A measure of alignment and efficiency is a measure of information content. It uses the only instrument for which a foreign host holds still.

The `.kcr`, `.knf` and `.kcs` triple holds the three sides of it. A crystal is information at its complexity, a noise floor is the part that carries nothing, and the construction set reconstructs information. A crystal is one type of information, and not the only type. Anything that needs a rebuild from its primitives takes a `.kcs`. Only the part already at its complexity takes a `.kcr`.

## The coherence state

Computation is a coherence state and not a set of mechanical operations. Host agnosticism follows from that one decision.

The internal architecture of the host does not matter. An LLM, a REST API, a database and a piece of bare-metal hardware are the same thing to it. Each becomes a simple oracle that answers binary questions. The language measures the resonance or the dissonance between those answers. It maps the pattern that results to a stable semantic landscape.

Nothing in the language depends on anything outside its own coherence, and so it scales without bound through a fractal mnemonic structure. Two branches collapse into a mnemonic, those mnemonics pair up to form higher-order states, and complex logic stays human-readable at every layer. A distributed system that processes thousands of variables reports its health, its intent or its blocks in a short string of four-character words.

### The branch pair

| left branch | right branch | pair state | mnemonic | meaning |
|---|---|---|---|---|
| lead (1,0) | void (0,0) | [lead, void] | core | The primary intent persists; the secondary path dissolved. |
| rite (0,1) | lead (1,0) | [rite, lead] | shift | Focus has migrated from the left domain to the right. |
| dual (1,1) | void (0,0) | [dual, void] | echo | An amplified state is sustained without new external input. |
| dual (1,1) | dual (1,1) | [dual, dual] | nexus | Max systemic coherence; both major systems are aligned. |

Each branch is a state, and every state is its two bits. A pair `[ ]` holds two branches at once, and a sequence `< >` holds one state over two cycles.

## The query protocol

The basic part of any system is an address of some type. Ask a question at the address to qualify it, and the operations that are legal assign coherence through a cost. A protocol with its root in addresses, qualifications and operational costs is a physics engine for semantics. Each system in existence recognizes an address space. Each system experiences friction in time, compute and latency. With that friction as the metric for coherence, the protocol evaluates truth by systemic alignment and efficiency, in place of rigid rules.

    [ address ] -> ( qualifier ) -> [ measured cost ] -> binary result (1 or 0)

### Protocol components

- **The address (`@`).** The destination system, node or property. It is agnostic: a memory address, a URI, an API endpoint, an LLM context key, or a key of `Lstar.klq` read through a language's `.klm`.
- **The qualifier (`?`).** The binary question asked at that address, phrased to demand a state validation and never a data payload.
- **The cost bound (`$`).** The max metric the host may spend to fetch the answer, in cycle times, latency, tokens or energy. An answer inside the threshold proves structural coherence. An answer past it drops into incoherence. A derivation gives the bound, and never an author; see below.

### The unbound pass

An ask with no bound returns the measured cost in place of a bit. That is a measurement, never a verdict, and it gives the bound its figure.

The spread of unbound costs across many asks is the baseline, written to `.knf`. Each bound after that is relative to the baseline. No absolute figure enters the language. Write `$10ms` into a query by hand, and you write a scale into the machine. At each other point, the machine has no optimization for any scale.

The unbound pass also says where to go. Expand a cheap address. Chain or prune an expensive one. A dendritic search with no such signal expands everywhere at once.

### Slicing a chain

A chain carries one cost, and one number names no part of it. The unbound ask goes over sets that cover the links of the chain, in a known order. Each ask covers half the links, and any two overlap on a quarter. The cost of each link comes out of all the answers together, in exact integers.

A chain read this way gives a profile where a total was, and the expensive link gets a name instead of an inference. The difference between two adjacent cuts does not do this. It lands the noise of two measurements on one link, and one link sits under the floor.

Cross-branch comparison follows from the slices. Each arrangement that produces an operator is a branch. Each branch slices into the same relation. A comparison of them link by link gives the best path for a given problem.

The comparison is the signed difference at each link, and never the totals. A total does not change when the two branches trade places, and which branch holds a link does. A total is blind to the question.

The sign at a link is lead or rite, inside the floor is dual, and pass marks where the sign changes. A branch that reads worse as a total can hold the cheapest link for the job. Only a sliced reading sees it.

### The gate

Before it reads any cost, the gate decides which arrangements hold the relation at all. It is orior's own descent. Each candidate arrangement is an alignment, and the cases of the relation are the needle. The descent places the case that prunes the most, and stops where the best case prunes nothing. The survivors are its answer.

The host plans it against arithmetic that each system that computes agrees about. The target gets only the cases that it placed. A plan that steers badly costs speed and never a wrong survivor, because survival is a conjunction.

### The bridge

An ask between languages goes to a key of `Lstar.klq`, through the `.klm` of a language. The key is a schema form name, and belongs to no target. The qualifier is a relation of the entries that the key names, and the relation has a witness or is open.

The text witnesses that two names are one operation, and only the part witnesses that they are two. Put two forms on the cases of the key. The first case apart closes them as two operations. Alike on each case asked, they stay open with their count of cases.

We know of no whole set of entries, and a reading of a part of one takes three values. A relation with a witness that holds reads 1 in each set with the part. A given name reads 0 against its absence in each such set. The rest is gray, no answer. A map from one language to another goes through the bridge, `cu.klm` to `Lstar.klq` to `sass.klm`. Each language maps once, to the bridge, and never to each other language.

The own table of the query protocol holds each step above, its status and the run behind it: [query_protocol_table.md](../../../theory/workbooks/Lstar_protocol/query_protocol_table.md).

The method does not get more complicated than this at any layer. Ask, and remember the answer. The baseline is asks in memory. The profile is asks in memory at each cut. The best path is the comparison of two sets of asks in memory. There is no model and no prediction.

Two readings that it has to keep straight.

- **A watchdog stop is not a cost.** An unbound ask still needs a wall or the loop hangs. But a hit on the wall is a censored sample, and not a measurement. A baseline built with no mark on them reads low.
- **A baseline goes stale.** The host under load now is not the host idle later. The reference ask goes beside the real one, with a measurement in the same conditions. It replaces a figure taken once and carried forward.

### The coherence metric

The protocol forces non-binary, messy system realities into a strict 1 or 0. It measures the relationship between the target state and the resource cost.

- **Input state 1, coherent or resonant.** The address exists, the qualifier is true, and the answer came back inside the legal cost budget.
- **Input state 0, incoherent or dissonant.** The address is not there, the qualifier is false, or the operation was too expensive. It timed out, threw an error, or took too many cycles.

- **No input state, gray.** A relation open on the part of a set read, as at a key of the bridge with no verdict, is no answer. It is not 0: void is an answer of no.

Slowness and friction equal an automatic 0. Incoherence is a systemic failure to align.

### Syntax architecture

```
// Step 1: query two independent external addresses
left_input  = @system.auth?is_active($5ms)
right_input = @db.user_session?is_valid($12ms)

// Step 2: the branch engine evaluates the pair
branch_result = [left_input, right_input]

// Step 3: resolution to mnemonic
output -> evaluate(branch_result)
```

### Direct protocol execution

| scenario | left address | right address | cost matrix | pair | mnemonic | meaning |
|---|---|---|---|---|---|---|
| Optimal path | Valid (1) | Valid (1) | both under budget | 1, 1 | dual | Total alignment; proceed at max priority. |
| Degraded path | Valid (1) | Valid (1) | right branch took too long | 1, 0 | lead | Left system is stable and right system is dragging; fall back to left context. |
| System failure | Timeout (0) | Error (0) | out of bounds | 0, 0 | void | The operation collapsed into noise; halt and reset state. |

## Shifts

A shift is not a mechanical memory copy. It is a migration of presence. A state moves from one side of the branch to the other, or a dominant system yields its alignment to its partner. The language shows it as a single state change over two consecutive evaluation cycles.

### Shift mechanics

A shift occurs when a system transitions from an asymmetrical state, 1,0 or 0,1, to its exact mirror image in the next cycle.

- **Shift right, lead to rite.** Presence migrates from the left domain to the right.
- **Shift left, rite to lead.** Presence migrates from the right domain to the left.

### High-order shift mnemonics

A pair of a past state and a present state compresses the transition into a four-character movement mnemonic.

| past (cycle N-1) | present (cycle N) | transition | mnemonic | meaning |
|---|---|---|---|---|
| lead (1,0) | rite (0,1) | 1,0 -> 0,1 | pass (shift right) | The left system passed its execution to the right system. |
| rite (0,1) | lead (1,0) | 0,1 -> 1,0 | back (shift left) | The right system yielded control or returned its state to the primary left system. |

```
[ shift right (pass) ] : cycle 1: (1,0) [lead] ----> cycle 2: (0,1) [rite]
[ shift left  (back) ] : cycle 1: (0,1) [rite] ----> cycle 2: (1,0) [lead]
```

### Structural shifts

Shifts also occur vertically in the tree, where a state broadens into a shared agreement or collapses back into one side.

- **Expansion to the right, rite to dual.** A single right-side presence convinces the left side to join it, and they escalate into a compound state. Mnemonic: join.
- **Collapse to the left, dual to lead.** A coherent compound state loses its right side to cost or to failure. Only the left side stays. Mnemonic: drop.

### A data handoff, in protocol

Two microservices or LLM contexts under query, `@system.A` and `@system.B`:

1. Cycle 1: `@system.A` works inside cost bounds, and `@system.B` is idle. The engine yields lead.
2. Cycle 2: `@system.A` finishes and goes idle, and `@system.B` picks up the task inside cost bounds. The engine yields rite.
3. The coherence engine registers the temporal sequence `<lead, rite>` and outputs pass, a clean uncorrupted shift right.

## Environmental base states

Where address validation and resource cost evaluate states, busy and error are not abstract concepts. They are measurable physical behaviors of a system under load, and the language grounds its basic states in friction, energy loss, synchronization and structural failure.

- **busy, friction or high mass.** Both systems respond and both sit on the edge of the allowed cost threshold. The states are valid and heavy, and they drag the cycle time down.
- **wait, potential or latency.** One system is responsive, and the other lags just enough to stall the branch evaluation with no failure. It is potential in store that waits on synchronization.
- **blok, resistance or wall.** An address is valid and returns a hard structural refusal or max friction. That stops any semantic evaluation across the branch.
- **gray, every state at once.** No ask went to a side yet, and the pair holds no reading. It is any of the states above until an ask comes. It is not void: void is an answer of no, and gray is no answer. The exit from gray is a first observation, fizz. The entry to it is the loss of the ability to ask, fuzz.

```
fuzz -> gray -> fizz <-> fuzz | fizz x> gray x> fuzz <-> fizz preserves atomicity
```

### High-order physics and error mnemonics

Track how an environmental state changes from cycle N-1 to cycle N, and you get a descriptive mnemonic for systemic health.

| past (cycle N-1) | present (cycle N) | transition | mnemonic | meaning |
|---|---|---|---|---|
| any stable state | void (0,0) | stable -> collapse | drop | Total decay. The connection or state dissolved into noise. |
| wait | void (0,0) | latency -> timeout | loss | Timeout or leak. Stored potential evaporated because the system waited too long. |
| busy | blok | friction -> refusal | jamm | System gridlock. High cycle times escalated into a structural lockup. |
| void (0,0) | dual (1,1) | zero -> resonance | sprk | Quantum spark. Instantaneous shift from absolute zero to perfect alignment. |
| any state | blok | state -> refusal | halt | Hard error. An unrecoverable operational boundary was hit; execution stops. |

## The coherence clock

The total state of a system reads as a clean four-character diagnostic stream. A live system that runs the language prints a terminal output that acts as a literal EKG for the architecture.

```
[sprk] -> [dual] -> [busy] -> [pass] -> [rite] -> [jamm] -> [halt]
(Init)   (Aligned) (Heavy)   (Shift)   (Right)   (Lockup)  (Error)
```

## The state-transition matrix

The physics of coherence from cycle N-1 to cycle N. A plot of the base binary pairs beside the environmental friction metrics shows how errors, shifts and steady states resolve into uniform four-character mnemonics.

| past (N-1) | dual (1,1) | lead (1,0) | rite (0,1) | void (0,0) | busy (heavy) | wait (delayed) | blok (refusal) | gray (unasked) |
|---|---|---|---|---|---|---|---|---|
| dual | nexus | drop | sync | drop | sync | sync | halt | fuzz |
| lead | join | core | pass | drop | sync | sync | halt | fuzz |
| rite | join | back | surv | drop | sync | sync | halt | fuzz |
| void | sprk | wake | wake | zero | sync | sync | halt | fuzz |
| busy | sync | sync | sync | drop | drag | sync | jamm | fuzz |
| wait | sync | sync | sync | loss | sync | hold | halt | fuzz |
| blok | sync | sync | sync | drop | sync | sync | dead | fuzz |
| gray | fizz | fizz | fizz | fizz | fizz | fizz | fizz | - |

### How the physics resolves

- **The diagonal, self-preservation.** nexus, core, surv, zero, drag, hold and dead are the static steady states. A system that does not change hums at its baseline energy.
- **The horizontal shift, pass and back.** A move between lead and rite creates an instant directional handoff.
- **The collapses, drop and jamm.** A shift from any active or friction state down to void or blok catches resource leaks, timeouts and gridlocks at once.
- **The intermediates, sync.** The default transition of balance, where a system moves between heavy environmental friction and a pure binary state. sync is a superstate, as gray is. A transition that the table marks sync passes through it. It enters by fuzz with the state that it left, and exits by fizz with the state that it reaches. That locks into the passage the identity that sync needs:

```
fuzz+in -> sync -> fizz+out
[dual] -(fuzz+dual)-> [sync] -(fizz+busy)-> [busy]
```

  A sync cell names no one transition and loses none: its two labels give back exactly each of the transitions that it covers.

## The high-energy transition matrix

dual at max potential is not a stable state. It is energetic and it wants to collapse, discharge or shift, and the language is dynamic because it treats dual as unstable. A system that goes from busy friction directly to dual alignment sheds its friction. The pipes are clear, and the system breaks through a bottleneck into full alignment. Here the generic sync placeholder goes away, and the map shows the exact states in transition.

| past (N-1) | dual (1,1) | lead (1,0) | rite (0,1) | void (0,0) |
|---|---|---|---|---|
| busy (friction) | surg (surge) | vent (vent/bleed) | vent (vent/bleed) | drop |
| wait (lagging) | snap (snap/lock) | lead | rite | loss |
| dual (max) | nexus (sustained) | tilt (tilt left) | tilt (tilt right) | fuse (blown) |

### The unstable physics

- **busy to dual is surg, surge.** The friction clears instantly and the trapped energy floods in. A massive temporary spike in throughput, which will either normalize or blow a fuse.
- **busy to lead or rite is vent.** The system had a bottleneck. It relieved pressure when it dropped one side of the branch, and vented its load down a single operational channel.
- **wait to dual is snap.** One side lagged and created systemic tension. The moment it catches up, the two sides snap into alignment like a closed circuit.
- **dual to lead or rite is tilt.** Because dual is unstable, the system decays to one side as soon as one address takes even a fraction of a cycle longer.
- **dual to void is fuse, a blown fuse.** Max potential collapses instantly to absolute zero with no gradual decay. The system tripped a breaker.

A heavy data operation then reads as a lifecycle:

```
[hold] ----> [snap] ----> [dual] ----> [tilt] ----> [surv]
(Waiting)    (Aligning)   (Peak)       (Decaying)   (Stable right)
```

## The transpiler mnemonics

The language has three sets of mnemonics: the high order language's words (`.g`), the four-character mnemonics a branch pair resolves to, and the transpiler's, below. Each is a relational matrix, and each maps onto the other two directly. A branch then resolves through all three at once, inside one branch or between two.

The transpiler's mnemonics are its word map. A thing takes the name of what it is, by the word that the industry already uses for it. The base words that each reader knows join them: `offset`, `move`, `copy`, `read`, `write`, `only`, `to`, `from`. A core op takes the name that Rust gives it: `add`, `sub`, `mul`, `div`, `neg`, `bitand`, `bitor`, `bitxor`, `shl`, `shr`, and the comparisons `lt`, `le`, `gt`, `ge`, `eq` and `ne`. A name is never apart from the thing it names: the thing is what it means.

Each word is a row of a language table in `src/lng`: `transpiler_lng.tsv`, `gnascor_hol_lng.tsv` or `gnascor_asm_lng.tsv`. `src/lng/lng_check.c` holds each name against what its form does, and each table against the others.

Each word is a morpheme, as a Chinese morpheme is. It carries what the thing is, and what it does where a word can say it. It also carries what else the thing holds: its width, its sign, its space, the condition of the operation. A name is those morphemes in a compound, and in a compound they carry the whole intent of the author. A reader who has the morphemes reads the name back into all that the author meant by it.

Words of three types name each form that the code generator writes (`src/cu/transpiler/rmc/machine_ir_types.h`). A reader reads a name off the matrices below, as a mnemonic off a pair.
- A thing word names what a form acts on. That is a register's class, a space of memory, a part of a word, or a piece of the text around a lane.
- A doing word names what the form does to it: a verb, or a comparison where the form sets a flag.
- A gluing word joins a name to another thing or to a condition.

A cell holds the name that its row and its column give. It holds `-` where the code generator writes no such form. It holds *needed* where the measuring stick (`src/cu/transpiler/vendor_bin_layouts/nvidia/measuring_stick.md`) writes one that no form gives. It holds `?` where a word is not yet firm.

**Thing words.**

| type | words |
|---|---|
| a register's class | `sign` (a signed byte of -1, 0 or 1), `byte` (8 bits), `signed_byte`, `halfword` (16 bits), `signed_halfword`, `word` (32 bits), `signed_word`, `wide` (64 bits), `signed_wide`, `predicate` |
| a space of memory | `global`, `parameter`, `launch`, `record`, `shared` |
| a part | `low`, `high`, `first`, `middle`, `last`, `left`, `right`, `x`, `y`, `z` |
| the text around a lane | `program`, `unit`, `step`, `lane`, `kernel`, `state`, `loop`, `label`, `error` |
| a bank a lane declares | `file`, `signs`, `out`, `atoms`, `temporaries`, `wides`, `words`, `members`, `predicates`, `states`, `fixed` |
| CUDA's own | `thread`, `block`, `grid`, `idx`, `dim`, `warp`, `size` |

**Doing words.** `set`, `copy`, `add`, `sub`, `borrow`, `mul`, `div`, `bitand`, `bitor`, `bitxor`, `shl`, `shr`, `funnel`, `select`, `neg`, `absolute`, `pack`, `unpack`, `test`, `load`, `store`, `ask`, `cast`, `exit`, `return`, `open`, `body`, `close`, `note`, `declare`, `start`, `next`, `dispatch`, `read`, `back`. The comparisons a test makes: `lt`, `le`, `gt`, `ge`, `eq`, `ne`, and against 0, `zero`, `nonzero` and `negative`. `constant` follows a load the part reads as never written, and `atomic` follows a doing word no other thread can come between.

**Gluing words.** `from`, `if`, `unless`, `and`, `or`. `and` and `or` glue a test to another flag, `test_wide_lt_and`, and `bitand` and `bitor` are the doing words, `word_bitand`.

### Arithmetic: the thing written, by the operation on it

| thing | set | copy | add | sub | borrow | mul | div | bitand | bitor | bitxor | shl, shr | select | neg | absolute |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| sign | `sign_set` | - | - | - | - | `sign_mul` | - | - | - | - | - | `sign_select` | `sign_neg` | `sign_absolute` |
| word | `word_set` | `word_copy` | `word_add` | `word_sub` | `word_borrow_read` | `word_mul` | `word_div` | `word_bitand` | `word_bitor` | `word_bitxor` | `word_shl`, `word_shr`, `word_funnel_right` | `word_select` | - | - |
| signed_word | - | - | - | - | - | - | *needed* | - | - | - | `signed_word_shr` | - | - | - |
| wide | - | - | `wide_add` | `wide_sub` | - | `wide_mul`, `wide_mul_word` | `wide_div` | `wide_bitand` | `wide_bitor` | `wide_bitxor` | `wide_shl`, `wide_shr` | `wide_select` | - | - |
| signed_wide | - | - | - | - | - | - | *needed* | - | - | - | `signed_wide_shr` | - | - | - |
| predicate | - | - | - | - | - | - | - | `predicate_bitand` | - | `predicate_bitxor` | - | - | - | - |

`not` is the bitwise not of `~`: `word_not`, `wide_not`. A chain's part follows the doing word: `word_add_first`, `word_add_middle`, `word_add_last`, `word_sub_first`, `word_sub_middle`, `word_sub_last`. The chain that leaves its borrow is `word_sub_first` and `word_sub_middle`, the top limb a `word_sub_middle` too, and `word_borrow_read` reads the borrow it leaves. A `mul`'s part follows it as well: `word_mul_add`, `word_mul_low`, `word_mul_high`, `wide_mul_word_add`.

### Tests: the thing read, by the comparison the flag holds

| thing | lt | le | gt | ge | eq | ne | zero | nonzero | negative |
|---|---|---|---|---|---|---|---|---|---|
| sign | - | - | `test_sign_gt` | - | - | `test_sign_ne` | - | - | - |
| word | `test_word_lt` | `test_word_le` | `test_word_gt` | `test_word_ge` | `test_word_eq` | `test_word_ne` | `test_word_zero` | `test_word_nonzero` | - |
| signed_word | `test_signed_word_lt` | `test_signed_word_le` | `test_signed_word_gt` | `test_signed_word_ge` | - | - | - | - | `test_signed_word_negative` |
| wide | `test_wide_lt` | `test_wide_le` | `test_wide_gt` | `test_wide_ge` | `test_wide_eq` | `test_wide_ne` | `test_wide_zero` | `test_wide_nonzero` | - |
| signed_wide | `test_signed_wide_lt` | `test_signed_wide_le` | `test_signed_wide_gt` | `test_signed_wide_ge` | - | - | - | - | - |

A test glued to another flag by C's `&&` or `||` folds into it: `test_wide_lt_and`, `test_word_nonzero_and`, `test_word_nonzero_or`, `test_wide_nonzero_and`, `test_wide_nonzero_or`.

### Conversions: the thing written, by the thing it is made from

| written | from byte | from signed_byte | from halfword | from signed_halfword | from word | from signed_word | from wide | from two words |
|---|---|---|---|---|---|---|---|---|
| word | `word_from_byte` | `word_from_signed_byte` | `word_from_halfword` | `word_from_signed_halfword` | - | - | `word_from_wide` | - |
| wide | - | - | - | - | `wide_from_word` | `wide_from_signed_word` | - | `wide_pack` |
| two words | - | - | - | - | - | - | `wide_unpack` | - |

A byte or a halfword lives in the low bits of a word. A word made from one extends it as its sign says. A cast takes its scope after it: `cast_global`.

### Memory: the space, by the operation in it

| space | load a word | load a wide | load a word the part reads as never written | store a word | store a wide | ask | add a word, atomic |
|---|---|---|---|---|---|---|---|
| global | `global_load_word` | `global_load_wide` | `global_load_constant_word` | - | `global_store_wide` | `global_load`, `global_atomic` | `global_add_atomic_word` |
| parameter | `parameter_load_word` | `parameter_load_wide` | - | - | - | - | - |
| launch | - | `launch_load_wide` | - | - | - | `launch_load` | - |
| record | - | - | - | `record_store_word` | - | - | - |

A name reads in this order: the space, the doing word, its qualifier and the width, as in `global_load_constant_word`. A load that extends a byte or a halfword to a word takes the narrow thing: `global_load_byte`, `global_load_signed_byte`, `global_load_halfword`, `global_load_signed_halfword`.

### Control: the operation, by the condition glued to it

| doing | always | if | unless |
|---|---|---|---|
| exit | - | `exit_if` | `exit_unless` |
| return | `return` | - | - |
| back to a loop | - | `loop_back_if` | - |
| error | - | `error_if` | `error_open_unless` |
| load a global word | `global_load_word` | `global_load_word_if` | - |
| make a wide from a word | `wide_from_word` | `wide_from_word_if` | - |
| ask | `global_load` | `global_load_if` | - |

A label takes the thing it marks: `label_loop`, `label_error`, `label_error_open`.

### The text around a lane: the thing, by what is done to it

| thing | open | body | close | note |
|---|---|---|---|---|
| program | - | - | - | `program_note` |
| step | - | - | - | `step_note` |
| lane | `lane_open` | `lane_body` | `lane_close` | - |
| kernel | `kernel_open` | - | `kernel_close` | - |
| shared | `shared_open` | - | `shared_close` | - |
| launch | `launch_open` | - | - | - |

A declaration takes the bank it declares: `declare_file`, `declare_signs`, `declare_out`, `declare_atoms`, `declare_temporaries`, `declare_wides`, `declare_members`, `declare_predicates`, `declare_fixed_words`, `declare_fixed_wides`, `declare_fixed_predicates`, `declare_states`. A target that clocks a lane a state at a time (`vhdl.krs`) takes `state` first: `state_start`, `state_open`, `state_next`, `state_loop`, `state_exit`, `state_dispatch`. `program_unit` is the program resident around the lane.

### CUDA's built-in variables: the variable, by its part

| variable | x | y | z |
|---|---|---|---|
| thread idx | `thread_idx_x` | `thread_idx_y` | `thread_idx_z` |
| block idx | `block_idx_x` | `block_idx_y` | `block_idx_z` |
| block dim | `block_dim_x` | `block_dim_y` | `block_dim_z` |
| grid dim | `grid_dim_x` | `grid_dim_y` | `grid_dim_z` |

`warp_size` is alone, as CUDA names it.

### How the words resolve

- **A thing word comes first.** The name of a form is the thing that it writes, and then what it does to it, `word_add`. The space comes first for memory, `global_load_word`, and the thing marked first for the text around a lane, `lane_open`.
- **Control comes first.** `exit` and `return` lead a name, `exit_if`, and so does a cast, `cast_global`, and a declaration, `declare_file`.
- **A test comes first where it sets a flag.** `test` is the doing word, then the thing it reads and the comparison the flag holds, `test_signed_word_lt`.
- **Gluing words come last or between.** `from` is between the thing written and the thing that it comes from. `if` and `unless` end the name of an operation under a flag. `and` and `or` end a test folded into another.
- **Sign goes before the width it signs.** `signed_word` and `signed_wide` are things of their own. `word` and `wide` with no sign before them have no sign. A doing word that writes the same for either sign takes no sign, `wide_add`.
- **A part follows what it is a part of.** `word_add_first`, `word_mul_low`, `thread_idx_x`.

## Open

1. **The baseline has no key.** A bound is relative to the baseline, and nothing says what the baseline is per. Per host is coarse enough to carry signal, and too coarse to remember a preference part by part. Per part and operator is the key that `.kdm` already uses. It splits the samples so fine that each one is noise. A chain clears the noise floor. Thus a per-part baseline has to come from chains. Nobody measured the chain length that makes one usable.

2. **A shift does not trigger an address change.** Nobody decided whether a pass should switch the primary communication channel to the right address on its own. The engine does neither today.

3. **Error transitions have names and no definitions.** jamm, halt and fuse have mnemonics and no defined recovery path. What a program does when a branch yields one is open. So is the mnemonic for a shift that collapses into void by accident.

4. **The matrices come by hand, sync is a catch-all, and the situation decides a label.** A person assigned each 0,1 pair in both tables above by a reading, and nothing generated them. `utils/maint/engine/order_check.py` reads both tables out of this file and counts them. Of 49 transitions in the first, 12 resolve to a unique name, and sync covers 22. Of the rest, drop covers 6, halt 5, join and wake 2 each. The second table is 8 of 12 unique, and vent and tilt cover 2 each.

   A name that covers many transitions is a choice. It is a defect where the name is all that a branch gets. The transitions under it then go away, and no later reading brings them back. The cost bound follows the opposite rule: an address that is not there, a false qualifier and a timeout all read 0. What separates them survives in the baseline, and not in the bit. Each name above that covers more than one transition owes an answer: where do its distinctions stay? sync at 22 owes the most.

   The answer is the pair. A transition is the state it left and the state it reached, and a name is a label read off that pair. With its pair, a transition under sync is still each one of the 22. A label lost or shared costs nothing that a branch can read.

   Check 13 in `order_check.py` proves what a label can still get wrong, from the two tables alone. Both tables name 12 transitions. 3 agree, and the second names 7 where the first says sync. 2 have different names:
   - dual to lead is drop in the first and tilt in the second;
   - dual to void is drop in the first and fuse in the second.

   Read from the other side of the branch, with lead and rite in each other's place. Three transitions then read otherwise in the first table:
   - dual to lead is drop where dual to rite is sync;
   - lead to lead is core where rite to rite is surv;
   - lead to rite is pass where rite to lead is back. That is the directional handoff that the first table describes.

   The situation of the reading decides a label, and never once for each situation. Two names for one pair are two candidates. The asks that read the transition choose between them as the gate chooses an arrangement. A bit excludes what does not hold, and a magnitude ranks the survivors. A choice that survives one situation is no answer for another.

   The protocol already carries what separates them. A side that reads 0 carries why (QueryType in `src/cu/transpiler/lstar/protocol/query/query_put.h`). It is past its bound, not satisfied, or ended.

   The transition dual to lead is tilt where the right side came in past its bound by a fraction of a cycle. That is the decay that this document describes. It is drop where the side did not answer at all. It is also drop where the side came in past the bound by the measure of a timeout.

   The transition dual to void reads the same way between fuse and drop. Both sides go at once with no decay, against a collapse through a timeout. A measure against the baseline in `.knf` sets where the line falls between a fraction and a timeout. Nobody writes it in.

   core and surv stay apart only where the side of the reading leaves a mark, and only the part can say. `utils/test/src/cu/transpiler/lstar/protocol/branch_side_check.c` puts two branches with the same work through the known order. The branch asked first changes each trial. The check solves each pass of each branch on its own, in exact integers. It compares the two at each link by a cross-multiplication of their exact costs. A trial counts once, by which branch is dearer in more of its comparisons.

   On the host, the branch asked first reads dearer in 12 of 29 trials that are not even, with no lean past twice the spread. Make one branch 512 reads dearer at each link. The cheaper then reads cheaper in 46 to 58 of 64 comparisons at each link, from both sides alike. On the host, a steady lead and a steady rite are one state seen from two sides. That holds for the host. A part whose side leaves a mark reads core and surv apart.

5. **A trace gives the state machine, and no syntax says how an operator writes a query loop.** `utils/maint/engine/gnascor_read.py` reads both tables out of this file.
   It takes a trace of asks a cycle at a time. That is the type and cost of the ask of each side, and the bound. It
   prints the coherence clock: a state each cycle, and one label each transition, decided in its situation.

   A side reads 1 where its ask satisfied inside the bound. The state blok is a side that ended its asker. The state wait is a satisfied side beside one past its bound. The state busy is two satisfied sides, each dearer than any satisfied ask of the baseline cycles of the trace. The states busy and tilt read against the largest satisfied cost of the baseline, and never against a figure written in.

   `--check` holds each rule on traces with known answers. Each of the 49 pairs that the tables name gets a label from its own candidates, in all 256 situations of two sides.

   A read of the tables against real asks says six things about them:

   - The states tilt and wait name one event. The state tilt is the decay of dual when one address takes a fraction longer.
     The state wait is one system that lags just enough to stall, with no failure. Read off asks, a satisfied side
     beside one a fraction late is wait. A dual whose side lags goes dual to wait, labeled sync. The transition dual to
     lead by tilt never arrives.
   - A name is for a state and for a transition. The second table labels wait to lead as lead, and wait to rite as rite.
     The name core is the pair 1,0 in the branch pair table, and lead to lead in the transition table. The name dual is
     the value 2 in the branch pair table, and the pair 1,1 everywhere else.
   - The state void does not separate two sides past the bound from two that did not hold. The type of each ask does.
     The trace keeps it where the state drops it.
   - Two prose rules carry exceptions the tables hold. Any state to blok is halt, and busy to blok is jamm and blok to blok is dead. Any stable state to void is drop, and dual to void is fuse where both sides go at once. The reader follows the tables, and the prose rules read as the defaults they are.
   - dual at max is not a stable state, and the list of static steady states holds dual to dual, nexus.
   - shift, in the branch pair table, has five characters where every other mnemonic has four.

   Doug decides which of these are intentional.

   gray is every state at once: a side not asked, and a pair with no reading. It stops the mnemonic layer from a collapse of a possibility that nobody observed. Only an ask collapses it. The reader reads a side written as - as unasked, and the pair as gray, whatever the other side read. A refusal still reads blok, since a refusal is an answer.

   Into gray from any other state is fuzz, and out of gray to any other state is fizz. A fizz never lands on gray, and gray never FUZZes. gray to gray is neither, and carries no label: the pair is still unasked. Those two exclusions make a trip through gray atomic. A fuzz opens it, one fizz closes it, and no fuzz opens inside another.

   The reader checks that over 500 drawn traces of 40 cycles. Each side comes from satisfied, heavy, not satisfied, late, ended and unasked. One more question is open beside them. Take a slice whose difference at each link sits inside the floor. It reads dual, as "Slicing a chain" has it, or gray, since it says neither branch is cheaper.

   sync passes the same way: fuzz+in into the sync superstate and fizz+out of it, the pair locked into the two labels. The reader prints each sync transition as that passage. `--check` reads back the exact pair of all 3,035 sync passages in its 500 drawn traces, from the labels alone.

   The loop runs on real asks. `utils/maint/engine/gnascor_trace.c` puts the sides of a scenario to the host through `query_put`. Each side is a run of asks between two reads of the clock that the protocol finds with asks. A side ends satisfied, unsatisfied, late, or not asked. Sixteen unbound satisfied runs give the bound: the largest, plus their spread, plus one step of the clock. A late side goes again until its run passes it.

   `gnascor_read.py --scenario` then holds every state read off the trace to the one its sides imply. `utils/maint/engine/gnascor_scenario.txt` runs drop, pass, join, a sync passage into wait, loss, fuzz and fizz through gray, fuse and sprk on the host, every state as implied (`utils/maint/engine/chain_check.sh`).

   Nobody started the syntax for a query loop yet.

6. **The high order language's mnemonics are not a matrix yet.** The three sets map onto each other only once the high order words are in a matrix of their own. The *needed* cells are the forms that the measuring stick asks for next.
