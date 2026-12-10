# Orior

An IDE, a transpiler and a search engine, in C and CUDA. Each number in the engine is an exact integer.

![The Edit view with a coherence file open, the bridge beside it and the terminal under it](ui/docs/img/window.png)

## The IDE (C)

- **impero** ([`ui/cli/`](ui/cli)), the program `imp`: the command-line IDE and the back end of the window. It holds each command, all state and all memory. It runs on Windows, macOS, Linux and other POSIX systems, AArch64 with NEON too.
- **tabvla** ([`ui/gui/src/`](ui/gui/src)), the program `tab`: the GUI front end, in native C on Windows, X11 on Linux and AppKit on macOS. Its menu actions are the commands of impero.

The editor reads the grammar of a file one time, and again only after the file changes. The highlight draws before the text appears.

## The transpiler (C, CUDA, C++)

The transpiler is a source-to-source compiler, and it needs impero.

- **Any language to any language.** A grammar TSV in the format of [`src/lng/`](src/lng) defines a language. [Atlas](theory/theory/atlas) proves the transform in Lean 4.
- **g**, the high-level language of gnascor, in [`src/lng/gnascor_hol_lng.tsv`](src/lng/gnascor_hol_lng.tsv).
- **gsm**, the assembly of gnascor: a relational assembly language (1,1→2; 0,1→1; 1,0→1; 0,0→0; 2,2→3 for uncertainty). [`src/lng/gnascor_asm_lng.tsv`](src/lng/gnascor_asm_lng.tsv) has the table, the mnemonics and the higher-order operators.
- **SASS**, the machine code of NVIDIA GPUs, for each architecture: native, resident, or a stream with context reuse.
- **VHDL** output, which Yosys and GHDL check.
- **Active automata learning.** Angluin's L\* with U\* (unknown coherence), the overseer and the conference turns the minimally adequate teacher (MAT) into a feedback loop. It learns the definitions of a target that has no description.
- **The vendor container** ([`src/cu/transpiler/vendor_bin_layouts/`](src/cu/transpiler/vendor_bin_layouts)): an empty vendor binary layout for machine code at run time.
- **Code signing.** A BLAKE3 hash of each line of the code goes into a Merkle DAG with a 32-word root. A seal can hold the vendor container to the code under that root, as measured boot does. Any tool that reads a TSV of BLAKE3 hashes can verify the signature file.

[The language: gnascor](docs/gnascor.md) covers g, gsm and the query protocol.

## The engine (C, CUDA, C++)

The engine measures the structure in an object with a permutation test. It keeps the counts of the object, shuffles their order, and measures what the shuffle removes. The engine rounds nothing, estimates nothing and trains nothing.

- **Search**: the [sift](docs/sift.md), the [permutation test](docs/method.md) and shift agreement.
- **Compression** near the information content of the data. It removes the noise of a fixed set of types, each one reproducible and fully random: N\* = {pink, Poisson, photon, Johnson–Nyquist, ...}. See [Compression](theory/workbooks/compression).
- **Error detection and correction** ([`src/cu/engine/runtime/obsignatio/`](src/cu/engine/runtime/obsignatio)). A BLAKE3 hash of each line of a file goes into a Merkle DAG. A flipped bit shows as the one line with a bad hash, and the engine repairs that line.
- **Out-of-core storage.** The data sets its own bounds, and the engine cuts nothing. Data that does not fit in memory stays on disk, and a window reads it.
- **The job scheduler** (tessera) sends the kernels (ribosomes) that the engine generates into the sandbox. Each kernel is one question.
- **The sandbox** (membrane): the vendor container, with an optional Merkle DAG seal.

## Build

The engine needs CMake, Ninja and a C11 compiler. impero and tabvla need Clang, with `llvm-rc` on Windows. On Linux the window speaks the X protocol itself, without an X11 library. [Setup](docs/setup.md) has the details of the engine, and [the page of the app](ui/README.md#running-it) lists the parts of impero and tabvla.

```sh
git clone --recurse-submodules https://github.com/dstroy0/orior.git && cd orior
utils/maint/engine/build_engine.sh  # the C engine: configure, build, run the graders
ui/cli/build.sh                     # impero, into build/cli/<target>/
ui/cli/build.sh window              # tabvla, into build/cli/<target>/
```

The submodules are MMgr and embedded_types. On Windows, build the engine with `utils/maint/engine/build_engine.ps1` in PowerShell, and build impero and tabvla in Git Bash.

The checks of the build:

1. Unity unit tests for each module of impero, in [`utils/test/ui/cli/src/`](utils/test/ui/cli/src).
2. Differential tests of the hot paths across toolchains (Clang/LLVM, GCC, cc), through the IR, the toolchain dumps and Ghidra.
3. Binary lifting: static analysis turns a binary into flat relations.
4. Hardware in the loop: an empty vendor container is the sandbox for a run on the hardware.

## Documentation

| page | what it covers |
| --- | --- |
| [Setup](docs/setup.md) | the dependencies, the build of the C engine, and the build of the search kernel with no build system |
| [The app](docs/app.md) | the IDE window and its command line |
| [Using it](docs/usage.md) | the measure on your own data, the six parts, and a C call to the search kernel |
| [The algorithm](docs/method.md) | the one construction, the six parts, and why nothing is bounded or tuned |
| [The engine](docs/engine.md) | the parts and their status, the files, the compression floor and the transforms |
| [The language: gnascor](docs/gnascor.md) | the internal language, the query protocol, and the transpiler |
| [The sift](docs/sift.md) | the search kernel, what each grader answers, and the renderer |
| [Why the count is exact](docs/ENGINE_PROOF.md) | the proofs that every probe set returns the exact count |
| [What those proofs license](docs/ENGINE_DIRECTIONS.md) | a search of an encoded corpus, a search by equality pattern, and a plan from the census alone |
| [Areas of research](docs/research.md) | what came back from each subject, and every row that failed |
| [Where to start reading](docs/research_papers.md) | the twenty-seven research papers, each with what it holds |
| [The conditions of use](docs/condition_of_use.md) | language, closed material, naming a writer, the scan of a patient, systems you do not own |
| [Contributing](CONTRIBUTING.md) and [security](SECURITY.md) | how to send a change, and how to report a weakness |

## Licensing

Orior is free to use under the AGPL, always. The commercial contract and the educator's license each bind the signer to each condition of use. [Licensing](docs/licensing.md) says which one governs a use.

**Author:** dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
