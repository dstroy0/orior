# Setup

You don't need a GPU, a service or a network connection for any of this. The one exception is the fetch scripts, in the list below.

## Python

You need Python 3.9 or newer. Its development ran on 3.14.

```sh
python -m pip install numpy
```

That is all you need for the measure, the reference, and every example that reads a text collection you already have. Other tools need one more package each, and each one tells you when that package is absent:

| package      | what needs it                                                     |
| ------------ | ----------------------------------------------------------------- |
| `numpy`      | the engine, and 75 call sites across the tree                     |
| `pypdf`      | reading papers, `utils/maint/data/salishan/get_papers.py --convert`     |
| `requests`   | the corpus fetchers under `utils/maint/data/fetch/` and `get_papers.py` |
| `matplotlib` | the corpus derivation figure                                      |
| `soundfile`  | the sound representation, which reads recordings                  |
| `Pillow`     | reading an image as a byte sequence                               |

Install a package when a tool asks for it. A tool that misses a package names the package and gives you the install line, and the rest of the tree retains working.

## The C engine

You need a C11 compiler and CMake, with Ninja as the generator. On Windows a bare `cmake` picks NMake and fails.

From a fresh clone, one command configures and builds the engine and runs the graders, the tests that check its answers:

```sh
utils/maint/engine/build_engine.sh               # configure, build, run the graders
utils/maint/engine/build_engine.sh --build-only  # configure and build, run nothing
```

On Windows, use `utils/maint/engine/build_engine.ps1`, which takes the same two forms. It imports the MSVC environment and compiles the device rasterizer. If you run the shell script from Git Bash instead, there is no MSVC environment, and the build uses gcc or clang.

The output goes to `build/engine_c/`. Nothing reads it back, and you can delete it whenever you like.

If you want more control, run CMake yourself:

```sh
cmake -S src/cu -B build/engine_c -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/engine_c
```

That builds the benches and the tests. Every target builds with GCC, Clang and MSVC except one: `bench_lattice` needs C99 `_Complex`, and MSVC provides those types without their operators. Build that one with GCC or Clang.

If all you want is the search kernel, you don't need a build system at all. It is four portable source groups and two include paths:

```sh
gcc -std=c11 -Iincludes/compute/instrument/orior -Iincludes/base/exact_types/integers your_program.c \
    includes/compute/instrument/orior/orior_*.c includes/compute/instrument/orior/scan.c \
    includes/base/exact_types/integers/exact_integer_*.c deps/base/includes/base/exact_types/integers/arm.c
```

## The research papers

You need XeLaTeX, from TeX Live or MiKTeX.

- The build runs XeLaTeX twice for each research paper. The first pass writes the table of contents and the second reads it.
- It uses XeLaTeX and not LuaLaTeX because arXiv runs XeLaTeX and does not run LuaLaTeX.
- The fonts are Charis SIL, DejaVu and TeX Gyre Termes Math. The build names each by file, and all ship with TeX Live 2025.

To build every research paper:

```sh
sh utils/maint/texbuild/build_theory.sh
```

The PDFs go to `build/theory/<research_paper>/main.pdf`. To build just one:

```sh
sh utils/maint/texbuild/build_theory.sh workbook
```

The build fails if a research paper misses a character. These papers print Salishan orthography, and a lost character would leave a page wrong with no warning.

To package a research paper for arXiv:

```sh
python utils/maint/texbuild/submission_package.py --arxiv <research_paper>
```

The package goes to `build/arxiv/<research_paper>.tar`. It includes a `00README.json` that tells arXiv to use XeLaTeX and TeX Live 2025.

## Text collections

None of them are in git. The scripts in `examples/` take the path to a text collection as an argument. Anything you already have will work.

To build the language collections this work measured, the scripts under `utils/maint/data/fetch/` fetch them from public archives:

```sh
python utils/maint/data/fetch/fetch_parallel_corpus.py
python utils/maint/data/fetch/fetch_treebanks.py
```

Each script names its source and writes under `build/corpora/`.

The Salishan papers come from the ICSNL archive:

```sh
python utils/maint/data/salishan/get_papers.py
```

You can't fetch the hand extractions. They are hand copies out of published papers, and the tree leaves them out, as [What is not here](research.md#what-is-not-here) explains. Everything that doesn't read a paper or one of those tables runs without them.

## The command line's tests

The harness builds the command line and runs its suites:

```sh
python utils/test/harness.py cli test                 every suite
python utils/test/harness.py cli test pg mysql        the suites you name
```

Some suites sign in to real servers: `test_db_servers`, `test_pg`, `test_mysql`, `test_ipp` and `test_ipp_jobs`. They need PostgreSQL, MySQL, MariaDB, an ssh server and a CUPS print server. The remote mode's suites also need a container that holds `imp`. The harness starts all six as containers of your own Docker:

```sh
python utils/test/harness.py services up       start the servers, and wait until each one answers
python utils/test/harness.py services status   show each server and its state
python utils/test/harness.py services down     remove the servers and their passwords
```

Each server listens on 127.0.0.1 only, on a port above the usual one. Thus the servers do not touch a database of your own. The harness makes the passwords and the ssh key at the first `up`, and keeps them in `build/services`. Only you can read that folder.

`cli test` finds the servers that run and tells the suites where they are. You set nothing yourself. The `imp` container shows the `imp` that `cli build` made. Build it before `up`.

The remote mode's suites also sign in to a far host over ssh, on port 22. Docker cannot give that port. Thus you name the host in `build/harness/remote_tests.json`. The host can be your own machine:

```json
{"host": "you@127.0.0.1", "imp": "/home/you/orior/build/cli/aarch64-unknown-linux-gnu/imp", "tree": "/home/you/orior"}
```

The CLI signs in with your key `~/.ssh/id_ed25519`. The host must take that key, and `~/.ssh/known_hosts` must know the host's own key. `cli test` reads the file and tells the suites. On Windows, `"wsl"` and `"wsl_imp"` name a WSL distribution and the path of `imp` in it.

A suite skips each check whose server or tool is not there, and says why. The doctor collects those reasons from the last `cli test`, looks at your machine, and tells you what to install or start:

```sh
python utils/test/harness.py doctor
```

These are the usual causes:

| The skip says | What to do |
| --- | --- |
| `ORIOR_PG_PASSWORD names no password` | `harness.py services up` |
| `no ssh or password is named for the tests` | `harness.py services up` |
| `ORIOR_CUPS names no server` | `harness.py services up` |
| `ORIOR_REMOTE_TEST_DOCKER and ORIOR_REMOTE_TEST_DOCKER_IMP name no container` | `harness.py services up imp` |
| `ORIOR_REMOTE_TEST_HOST ... name no far tree` | name the far host in `build/harness/remote_tests.json` |
| `no Python with pytest on this machine` | install pytest for the first `python3` on your PATH |
| `no keychain on this machine` | on Linux, install `secret-tool` (package `libsecret-tools`) and run a Secret Service, such as GNOME Keyring |

The servers need Docker with Linux containers. On Linux, add yourself to the `docker` group once (`sudo usermod -aG docker $USER`), and then log in again.

## Checks

```sh
python utils/maint/prose/docs_check      the register check over every document and comment
python utils/maint/catalog/catalog.py --check       every example carries its catalog number
python utils/maint/catalog/catalog_verify.py        where an example's description and its code disagree
python utils/maint/tree/write_survey.py          every file write in the tree, and where it lands
```

`.githooks/pre-commit` runs the first of these. Turn it on once for each clone:

```sh
git config core.hooksPath .githooks
```

**Author:** dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
