# The language: gnascor

The goal is to compile a program written in gnascor into any language, even one that nobody saw before. The goal is also a proof that it is the same program everywhere. When the target language is unknown, the engine works it out with questions to it.

- [gnascor.md](https://github.com/dstroy0/orior/blob/main/src/cu/transpiler/gnascor.md) describes the language part by part.
- [engine_plan.md](https://github.com/dstroy0/orior/blob/main/src/engine_plan.md) lists the work still open.

There are two pieces:

- **gnascor** is the internal language. `.g` is the high order language and `.gsm` is its assembly. gnascor is a design, and not a discovery, and you write programs in it. Its vocabulary does not change.
- **`L*`** maps gnascor onto each target's own definitions. This is the part the engine works out.

**The language rests on one idea: information is coherence.** A description at its Kolmogorov complexity has no repetition in it. Every bit counts, and no part of it predicts another. A system at full coherence has the same property, seen from the other side. Its parts agree, and the friction between them is as low as it can go. The idea is that compression and coherence are the same measurement from two directions.

This is the start point of the design. It is not a result, and each part built on it has a test of its own.

Before you meet any system, what you know is relations. `1,1 -> 2` is a relation, not an addition, because addition is a definition. Every system that computes agrees on the relation, and each one defines it in its own way.

## The query protocol

Each question of the engine takes the same form, and the work-out of a language uses these questions:

    [ address ] -> ( qualifier ) -> [ measured cost ] -> binary result (1 or 0)

- **The address** names the target. It can be a memory address, a URI, an API endpoint, an LLM context key, a register, or a key of `Lstar.klq`. `Lstar.klq` is the bridge between languages. The form names of the schema are its keys, and a read of it goes through the `.klm` of each language.
- **The qualifier** is a yes or no question asked at that address. It always asks the target to confirm a state and never asks it for data.
- **The cost bound** is the max the target may spend to answer. Nobody writes this field by hand. A question asked with no bound gets back the cost instead of a bit. The spread of those costs becomes the baseline, and each later bound rests on it.

**Gate first, then rank. Never one combined score.** A relation either holds or it doesn't, and that answer has no noise in it. A cost is a measurement, and each measured cost has noise. The gate decides which candidates pass, and the rank puts the survivors in order. The two are never added together. [query_protocol_table.md](https://github.com/dstroy0/orior/blob/main/theory/workbooks/Lstar_protocol/query_protocol_table.md) walks through the protocol step by step.

Two branches combine into a pair, and each pair has a four-character name:

| left branch | right branch | pair state | mnemonic | meaning                                                     |
| ----------- | ------------ | ---------- | -------- | ----------------------------------------------------------- |
| lead (1,0)  | void (0,0)   | [lead, void] | core   | The primary intent persists; the secondary path dissolved.  |
| rite (0,1)  | lead (1,0)   | [rite, lead] | shift  | Focus has migrated from the left domain to the right.       |
| dual (1,1)  | void (0,0)   | [dual, void] | echo   | An amplified state is sustained without new external input. |
| dual (1,1)  | dual (1,1)   | [dual, dual] | nexus  | Max systemic coherence; both major systems are aligned.     |

Each branch is a state, and every state is its two bits. A pair `[ ]` holds two branches at once, and a sequence `< >` holds one state over two cycles.

## The transpiler

The transpiler has two jobs. It writes the record machine's programs for a particular part, and it asks the questions that teach the engine about that part.

- `keymath` writes the record programs.
- `key_schedule` positions them out.
- `cycle` runs them on the device and checks them against a reference run on the host.

The code generator writes each program's lane from a ruleset, with one `.krs` file per language. A check compares each lane that the device writes word for word against the lane of the host.

| directory                                                                                                  | what it holds                                                                                                                                                       |
| ---------------------------------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| [`src/cu/transpiler/lstar/protocol/`](https://github.com/dstroy0/orior/tree/main/src/cu/transpiler/lstar/protocol)     | the query protocol on the host: one ask (`query_put`), every arrangement of primitives that produces a relation (`chain_build`), and the order of asks (`ask_order`) |
| [`src/cu/transpiler/rmc/`](https://github.com/dstroy0/orior/tree/main/src/cu/transpiler/rmc) | the code generator the record machine writes a program's lane with, from the rulesets |
| [`includes/text/parsers/`](https://github.com/dstroy0/orior/tree/main/includes/text/parsers) | the line reader, the folders of the tree, and the who table |
| [`src/cu/transpiler/lstar/protocol/table/`](https://github.com/dstroy0/orior/tree/main/src/cu/transpiler/lstar/protocol/table) | the rulesets, one `.krs` file per language, each language's `.klm`, the bridge `Lstar.klq`, and each part's `.kdm` and `.ksc` |
| [`src/cu/transpiler/vendor_bin_layouts/nvidia/`](https://github.com/dstroy0/orior/tree/main/src/cu/transpiler/vendor_bin_layouts/nvidia) | one line of SASS turned into the sixteen bytes the part runs, and a cubin written from a kernel's machine code |
| [`src/cu/transpiler/vendor_bin_layouts/`](https://github.com/dstroy0/orior/tree/main/src/cu/transpiler/vendor_bin_layouts) | one emitter, every container: it reads a layout file and writes what that layout describes |
| [`src/cu/transpiler/lstar/interface/`](https://github.com/dstroy0/orior/tree/main/src/cu/transpiler/lstar/interface)     | the cell, a probe runner: a probe asks the target one question in a child process the cell can lose                                                                 |
| [`examples/qasm/`](https://github.com/dstroy0/orior/tree/main/examples/qasm)                                         | exact qubit states, read from OpenQASM                                                                                                                              |

The method works like this. Write C source, read the SASS that it compiles to, and compare that with the output of NVIDIA's compiler for the same program (Q17). A question to the part checks each field that a `.krs` file fills in by hand, as the question of `loop_back_if` to sm_86 does (Q16).

**Author:** dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
