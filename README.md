# Orior

Orior is a research project with three parts: an IDE, a source-to-source compiler (the transpiler),
and a data analysis engine. The IDE is in C. The transpiler and the engine are in C, CUDA and C++.

![The Edit view with a coherence file open, the bridge beside it and the terminal under it](ui/docs/img/window.png)

## The IDE

The IDE has two programs.

- **impero** ([`ui/cli/`](ui/cli)), the program `imp`, is a command-line IDE. It also runs behind the
  window. It holds all commands, all state and all memory. It runs on Windows, macOS, Linux and other
  POSIX systems, on x86-64 and on AArch64.
- **tabvla** ([`ui/gui/src/`](ui/gui/src)), the program `tab`, is the window. It is native C on each
  system: Win32 on Windows, X11 on Linux and AppKit on macOS. Each of its menu items runs an impero
  command.

The editor parses a file once, and parses it again only after the file changes.

## The transpiler

The transpiler translates source code from one language to another. It needs impero.

- **Languages as tables.** A grammar table in [`src/lng/`](src/lng) defines each language, as a TSV
  file. The Lean 4 files in [`theory/lng/`](theory/lng) check the tables and the translation, and
  [Atlas](theory/theory/atlas) explains the method.
- **g and gsm.** These are the two languages of the project: g, a high-level language, and gsm, an
  assembly language. Their tables are [`src/lng/gnascor_hol_lng.tsv`](src/lng/gnascor_hol_lng.tsv)
  and [`src/lng/gnascor_asm_lng.tsv`](src/lng/gnascor_asm_lng.tsv).
- **Targets.** The transpiler writes SASS, the machine code of NVIDIA GPUs, for each architecture.
  It also writes VHDL, which Yosys and GHDL check.
- **Unknown targets.** An implementation of Angluin's L\* algorithm learns how a target
  behaves when it has no documentation.
- **A container for vendor code** ([`src/cu/transpiler/vendor_bin_layouts/`](src/cu/transpiler/vendor_bin_layouts)).
  It holds machine code at run time.
- **Code signatures.** A BLAKE3 hash of each line of code goes into a Merkle DAG. A seal can tie the
  vendor container to the code under the DAG's root, as measured boot does. Any tool that reads a
  TSV of BLAKE3 hashes can check the signature file.

[gnascor](docs/gnascor.md) describes g, gsm and the query protocol.

## The engine

The engine finds structure in data with a permutation test. It counts what is in the data, shuffles
the order, and measures what the shuffle destroys. It uses exact integer arithmetic, and it does not
train a model.

- **Search**: the [sift](docs/sift.md), the [permutation test](docs/method.md), and shift agreement.
- **Compression.** The engine removes noise of known types that it can reproduce exactly, such as pink,
  Poisson, photon and Johnson–Nyquist noise. The catalog of noise categories in
  [`includes/compute/instrument/noise_catalog/`](https://github.com/dstroy0/arto/tree/main/includes/compute/instrument/noise_catalog) holds 38 of them, and a Lean project checks it.
  **Arto** ([`ui/arto/`](https://github.com/dstroy0/arto/tree/main/ui/arto)) compresses a file or a store into its crystal, on the host or on the
  GPU, inside the memory that `-M` gives it. On Linux, `arto -F` mounts crystals as a folder, read
  only, through FUSE. See [arto](docs/arto.md) and [Compression](theory/workbooks/compression).
- **Error detection and correction** ([`includes/codecs/obsignatio/`](https://github.com/dstroy0/base/tree/main/includes/codecs/obsignatio), and its device kernels in
  [`includes/codecs/obsignatio/`](https://github.com/dstroy0/base/tree/main/includes/codecs/obsignatio)).
  A BLAKE3 hash of each line of a file goes into a Merkle DAG. A flipped bit shows as one line with a
  bad hash, and the engine repairs that line.
- **Data larger than memory.** Data that does not fit in memory stays on disk, and the engine reads it
  through a window.
- **Jobs.** The scheduler, tessera, runs the GPU kernels that the engine generates. Each kernel
  answers one question, and runs in the vendor container.

## Build

The engine needs CMake, Ninja and a C11 compiler. impero and tabvla need Clang, and
`llvm-rc` on Windows. On Linux the window talks to the X server directly, with no X11 library.
[Setup](docs/setup.md) has the details for the engine, and [the app page](ui/README.md#running-it)
lists the parts of impero and tabvla.

```sh
git clone --recurse-submodules https://github.com/dstroy0/orior.git && cd orior
utils/maint/engine/build_engine.sh  # the C engine: configure, build, run the graders
ui/cli/build.sh                     # impero, into build/cli/<target>/
ui/cli/build.sh window              # tabvla, into build/cli/<target>/
```

The submodules are MMgr, embedded_types, base, window, arto and tessera. On Windows, build the engine with
`utils/maint/engine/build_engine.ps1` in PowerShell, and build impero and tabvla in Git Bash.

The tests:

1. Unity unit tests for each module of impero, in [`utils/test/ui/cli/src/`](utils/test/ui/cli/src).
2. Differential tests of the hot paths across compilers (Clang, GCC, cc). They compare the IR, the
   compiler output and a Ghidra reading of the binary.
3. Binary lifting: static analysis turns a binary into flat relations.
4. Hardware in the loop: tests run on real hardware, inside an empty vendor container.

## Documentation

| page | what it covers |
| --- | --- |
| [Setup](docs/setup.md) | the dependencies, the build of the C engine, and the build of the search kernel with no build system |
| [The app](docs/app.md) | the IDE window and its command line |
| [Using it](docs/usage.md) | how to measure your own data, the six parts, and a C call to the search kernel |
| [The algorithm](docs/method.md) | the construction, the six parts, and why nothing has a bound or a tuned value |
| [The engine](docs/engine.md) | the parts and their status, the files, the compression floor and the transforms |
| [The language: gnascor](docs/gnascor.md) | the internal language, the query protocol, and the transpiler |
| [The sift](docs/sift.md) | the search kernel, what each grader answers, and the renderer |
| [arto](docs/arto.md) | the compressor: its command line, its memory, its tiles, the mount and the noise catalog |
| [Why the count is exact](docs/ENGINE_PROOF.md) | the proofs that every probe set returns the exact count |
| [What those proofs allow](docs/ENGINE_DIRECTIONS.md) | a search of an encoded corpus, a search by equality pattern, and a plan from the census alone |
| [Areas of research](docs/research.md) | the results of each subject, and every row that failed |
| [Where to start reading](docs/research_papers.md) | the twenty-seven research papers, each with what it holds |
| [The conditions of use](docs/condition_of_use.md) | language, closed material, naming a writer, the scan of a patient, systems you do not own |
| [Contributing](CONTRIBUTING.md) and [security](SECURITY.md) | how to send a change, and how to report a weakness |

## Licensing

Orior is free to use under the AGPL, always. A game for consumers takes the AGPL with the game exception, and can keep its own code closed. The exception reaches no other use. The commercial contract and the educator's license each bind the signer to each condition of use. [Licensing](docs/licensing.md) says which one governs a use.

**Author:** dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
