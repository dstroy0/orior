# Orior

An IDE, a transpiler and a search engine, written in C and CUDA. Every number in the engine is an exact integer.

[Setup](docs/setup.md) · [The app](docs/app.md) · [Using it](docs/usage.md) · [The algorithm](docs/method.md) · [The engine](docs/engine.md) · [Areas of research](docs/research.md) · [Licensing](docs/licensing.md)

![The Edit view with a coherence file open, the bridge beside it and the terminal under it](ui/docs/img/window.png)

The engine measures the structure in an object against a permutation null. It keeps the object's counts, shuffles their order, and measures what the shuffle destroyed. Nothing is rounded, estimated or trained. The transpiler compiles a program written in [gnascor](docs/gnascor.md) into each target language. Angluin's L\*, with U\*, the overseer and the conference, works out the definitions of a target that nobody described.

What the work claims, what it does not claim, and the results are on the [home page of the docs](docs/index.md). [Areas of research](docs/research.md) has every result, the failed ones too. [Where to start reading](docs/research_papers.md) lists the twenty-four research papers.

## The IDE (C)

- **impero** ([`ui/cli/`](ui/cli)), the program `imp`, is the command-line IDE and the library the window links. It holds every command, all state and all memory. It targets Windows, macOS, Linux and other POSIX systems, AArch64 with NEON among them.
- **tabvla** ([`ui/gui/src/`](ui/gui/src)), the program `tab`, is the window: native C on Windows, and on Linux under X11. impero is built in, and its commands are the window's menu actions. The editor is the center of the window. Each frame draws on a thread of its own ([`ui/cli/src/editor/view.c`](ui/cli/src/editor/view.c)). The window does not build on macOS.

The editor keeps a project as a tree: the filesystem is the trunk and the files are the branches. The tree walk gives each branch its grammar and syntax rules once. A file gets them again only when it changes or saves, and it rejoins the tree through a FIFO write scheduler. The highlight draws before the text appears.

Memory use, CPU use and speed against other IDEs, Vim and Neovim: measurement pending.

How the build is checked:

1. Unity unit tests cover each CLI module, in the suites under [`utils/test/src/ui/cli/unit/`](utils/test/src/ui/cli/unit).
2. Hot paths are compared across toolchains (Clang/LLVM, GCC, cc) through the IR, the toolchain dumps and Ghidra.
3. Static analysis puts a binary into flat binary relations.
4. An empty vendor container is the sandbox for hardware execution. Any part of a binary can go into it, to check how the platform runs it.
5. The two together with the toolchain comparison give a differential of the IR for each target platform, end to end. Where the hardware is there, it checks the run on the target too. This lowers the risk that a bug nobody foresaw damages costly hardware, as in functional safety and aerospace.

## The transpiler (C, CUDA, C++)

The transpiler depends on impero.

- **Zero-trust sealing.** A BLAKE3 hash of each line of the codebase accumulates into a 32-word Merkle DAG root. The vendor container can be sealed to run only under that root, and the pipeline of execution is then zero-trust. A signature file is small and archivable, and anyone can make it again. Any tool that reads a TSV of BLAKE3 hashes and the DAG checks it after the fact. A certifying body can disassemble a medical device, fingerprint its binaries, and compare the fingerprint 1:1 with the signature file on its register.
- **Any language to any language.** A grammar TSV in the format of [`src/lng/`](src/lng) defines a language.
- **VHDL**, checked with Yosys and GHDL.
- **SASS**: native, resident and streaming (context reuse), for any architecture.
- **Streaming**: gsm streams into the vendor container, and the transpiler turns it on the fly.
- **The L\* query protocol**: Angluin's L\* with orior's U\* (unknown coherence), the overseer and the conference. These three turn the minimally adequate teacher (MAT) into a loop of reinforcement feedback.
- **The vendor container** ([`src/cu/transpiler/vendor_bin_layouts/`](src/cu/transpiler/vendor_bin_layouts)): an empty vendor binary layout, ready for machine code on the fly.
- **gsm**, gnascor assembly: pure relational binary assembly (1,1→2; 0,1→1; 1,0→1; 0,0→0; 2,2→3 for uncertainty), written as mnemonics. [`src/lng/gnascor_asm_lng.tsv`](src/lng/gnascor_asm_lng.tsv) has the table, the mnemonics and the higher-order operators.
- **g**, the gnascor high-order language, in [`src/lng/gnascor_hol_lng.tsv`](src/lng/gnascor_hol_lng.tsv).

[The language: gnascor](docs/gnascor.md) covers both, and the query protocol.

## The engine (C, CUDA, C++)

**Ingest**

- **Compression** comes close to the information content of the data. It takes the noise out with a fixed set of noise types, each reproducible and fully random: N\* = {pink, Poisson, photon, Johnson–Nyquist, ...}. See [Compression](theory/workbooks/compression).
- **File ECC.** obsignatio seals each file with a BLAKE3 hash of each line, into a 32-word Merkle DAG. The signature file beside the file has the line hashes. A flipped bit shows as the one line whose hash no longer matches, and obsignatio heals it there. The compression needs this: data in a lattice with its noise out needs error correction that is close to perfect. With 256 bits of BLAKE3, two lines with one hash are negligibly likely. The seal does not need BLAKE3: a longer, newer or stronger hash can take its place, and a longer hash misses fewer errors. See [`src/cu/engine/runtime/obsignatio/`](src/cu/engine/runtime/obsignatio).
- **Storage.** The base storage class is the Atom (n·n^n^n virtual bytes). The data sets its own bounds, and nothing is cut. What does not fit in memory stays on disk, and a window reads it.

**Runtime**

- **membrane**: the vendor container, with an optional Merkle DAG seal.
- **tessera**: the job scheduler, which sends out ribosomes.
- **ribosomes**: native programs that the engine emits. Inside the membrane, a ribosome is a nucleus.
- **engine**: puts each question as a ribosome and emits it into the membrane.

**Search**: the [sift](docs/sift.md), the [permutation null](docs/method.md) and shift agreement.

## Build

The engine needs CMake, Ninja and a C11 compiler. impero and tabvla need Clang, with `llvm-rc` on Windows. On Linux the window speaks the X protocol itself and needs no X11 library. [Setup](docs/setup.md) gives the engine's details. The build of impero and tabvla checks for each part it needs before it starts, and [the app's own page](ui/README.md#running-it) lists them.

```sh
git clone --recurse-submodules https://github.com/dstroy0/orior.git && cd orior
utils/maint/engine/build_engine.sh  # the C engine: configure, build, run the graders
ui/cli/build.sh                     # impero, into build/cli/<target>/
ui/cli/build.sh window              # tabvla, into build/cli/<target>/
```

The submodules are MMgr and embedded_types. On Windows the engine builds with `utils/maint/engine/build_engine.ps1` in PowerShell, and impero and tabvla build under the bash of Git. [The app](docs/app.md) covers the IDE in use.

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
| [Where to start reading](docs/research_papers.md) | the twenty-four research papers, each with what it holds |
| [The conditions of use](docs/condition_of_use.md) | language, closed material, naming a writer, the scan of a patient, systems you do not own |

## Contributing and security

See [CONTRIBUTING.md](CONTRIBUTING.md) and [SECURITY.md](SECURITY.md).

## Licensing

Orior is free to use under the AGPL, always. The other two licenses are a negotiated commercial contract and an educator's license, and each binds whoever signs it to every condition of use. [Licensing](docs/licensing.md) says which one governs a use.

**Author:** dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
