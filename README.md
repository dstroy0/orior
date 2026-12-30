# Orior

[![bounds](https://github.com/dstroy0/orior/actions/workflows/bounds.yml/badge.svg?branch=main)](https://github.com/dstroy0/orior/actions/workflows/bounds.yml)
[![codeql](https://github.com/dstroy0/orior/actions/workflows/codeql.yml/badge.svg?branch=main)](https://github.com/dstroy0/orior/actions/workflows/codeql.yml)
[![docs](https://github.com/dstroy0/orior/actions/workflows/docs.yml/badge.svg?branch=main)](https://github.com/dstroy0/orior/actions/workflows/docs.yml)
[![sonarcloud](https://github.com/dstroy0/orior/actions/workflows/sonarcloud.yml/badge.svg?branch=main)](https://github.com/dstroy0/orior/actions/workflows/sonarcloud.yml)
[![quality gate](https://sonarcloud.io/api/project_badges/measure?project=dstroy0_orior&metric=alert_status)](https://sonarcloud.io/summary/new_code?id=dstroy0_orior)

Orior is a data analysis engine. It is in C, CUDA and C++.

Its other parts are in repositories of their own:

| repository | what it holds |
| --- | --- |
| [tabvla](https://github.com/dstroy0/tabvla) | the IDE: impero, a command-line IDE, and tabvla, its window |
| [verto](https://github.com/dstroy0/verto) | the transpiler, which translates source code from one language to another |
| [LStar](https://github.com/dstroy0/LStar) | the implementation of Angluin's L\* algorithm, which learns how a target behaves |

## The engine

The engine finds structure in data with a permutation test. It counts what is in the data, shuffles
the order, and measures what the shuffle destroys. It uses exact integer arithmetic, and it does not
train a model.

- **Search**: the [sift](docs/sift.md), the [permutation test](docs/method.md), and shift agreement.
- **Compression.** The engine removes noise of known types that it can reproduce exactly, such as pink,
  Poisson, photon and Johnson–Nyquist noise. The catalog of noise categories in
  [`deps/arto/includes/compute/instrument/noise_catalog/`](https://github.com/dstroy0/arto/tree/main/includes/compute/instrument/noise_catalog) holds 38 of them, and a Lean project checks it.
  **Arto** ([`deps/arto/ui/arto/`](https://github.com/dstroy0/arto/tree/main/ui/arto)) compresses a file or a store into its crystal, on the host or on the
  GPU, inside the memory that `-M` gives it. On Linux, `arto -F` mounts crystals as a folder, read
  only, through FUSE. See [arto](https://github.com/dstroy0/arto/blob/main/docs/arto.md) and [Compression](https://github.com/dstroy0/arto/tree/main/theory/workbooks/compression).
- **Error detection and correction** ([`deps/base/includes/codecs/obsignatio/`](https://github.com/dstroy0/base/tree/main/includes/codecs/obsignatio), and its device kernels in
  [`deps/base/includes/codecs/obsignatio/`](https://github.com/dstroy0/base/tree/main/includes/codecs/obsignatio)).
  A BLAKE3 hash of each line of a file goes into a Merkle DAG. A flipped bit shows as one line with a
  bad hash, and the engine repairs that line.
- **Data larger than memory.** Data that does not fit in memory stays on disk, and the engine reads it
  through a window.
- **Jobs.** The scheduler, tessera, runs the GPU kernels that the engine generates. Each kernel
  answers one question, and runs in the vendor container.

## Build

The engine needs CMake, Ninja and a C11 compiler. [Setup](docs/setup.md) has the details.

```sh
git clone --recurse-submodules https://github.com/dstroy0/orior.git && cd orior
utils/maint/engine/build_engine.sh  # the C engine: configure, build, run the graders
```

The submodules are MMgr, embedded_types, export, base, arto and tessera. On Windows, build the engine with
`utils/maint/engine/build_engine.ps1` in PowerShell.

The tests:

1. Differential tests of the hot paths across compilers (Clang, GCC, cc). They compare the IR, the
   compiler output and a Ghidra reading of the binary.
2. Binary lifting: static analysis turns a binary into flat relations.
3. Hardware in the loop: tests run on real hardware, inside an empty vendor container.

## Documentation

| page | what it covers |
| --- | --- |
| [Setup](docs/setup.md) | the dependencies, the build of the C engine, and the build of the search kernel with no build system |
| [Using it](docs/usage.md) | how to measure your own data, the six parts, and a C call to the search kernel |
| [The algorithm](docs/method.md) | the construction, the six parts, and why nothing has a bound or a tuned value |
| [The engine](docs/engine.md) | the parts and their status, the files, the compression floor and the transforms |
| [The language: gnascor](https://github.com/dstroy0/verto/blob/main/docs/gnascor.md) | the internal language, the query protocol, and the transpiler |
| [The sift](docs/sift.md) | the search kernel, what each grader answers, and the renderer |
| [arto](https://github.com/dstroy0/arto/blob/main/docs/arto.md) | the compressor: its command line, its memory, its tiles, the mount and the noise catalog |
| [Why the count is exact](docs/ENGINE_PROOF.md) | the proofs that every probe set returns the exact count |
| [What those proofs allow](docs/ENGINE_DIRECTIONS.md) | a search of an encoded corpus, a search by equality pattern, and a plan from the census alone |
| [Areas of research](docs/research.md) | the results of each subject, and every row that failed |
| [Where to start reading](docs/research_papers.md) | the twenty-seven research papers, each with what it holds |
| [The conditions of use](docs/condition_of_use.md) | language, closed material, naming a writer, the scan of a patient, systems you do not own |
| [Contributing](CONTRIBUTING.md) and [security](SECURITY.md) | how to send a change, and how to report a weakness |

## Licensing

Orior is free to use under the AGPL, always. The commercial contract and the educator's license each bind the signer to each condition of use. [Licensing](docs/licensing.md) says which one governs a use.

**Author:** dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
