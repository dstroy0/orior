# Splitting the repository: `internal` for the advantage, `main` for the precision work

Written 2026-09-11. **Douglas runs each git command below.** Nobody ran any of it yet. Version
control is his, and the one break of that rule was a branch that nobody asked for.

---

## 1. The trap, which decides the whole shape

**A branch does not remove history.** If the advantage work is already committed on `main`, then

    git branch internal

leaves each one of those commits on `main` as well. Both branches share the same ancestry. Anyone
who clones `main` gets the advantage work out of the history, even where no single advantage file
is in the working tree. Then `git log -p` reads it back in full.

Thus the split cannot be "branch off the internal work". It has to be **a new start of `main` with
no shared history**, while `internal` keeps all of it.

    internal    the current history, untouched, everything in it
    main        a new ROOT commit containing only the external set, no ancestor in common

That is an orphan branch. It is not a rewrite: nothing goes away, nothing gets a rebase, and
`internal` still holds each commit that it holds now.

## 2. The external set cannot build or verify as it is

Two dependencies reach out of the external set into withheld files. Both need a fix first, or
`main` ships hollow. That is the thing that the gatekeeper test forbids.

**`bench_ntt_cuda.cu` must come along.** `gpu_multiply.py` runs `build/bench_ntt_cuda.exe` and says
`build it first: powershell src/scripts/build_ntt.ps1`, which compiles `src/bench/bench_ntt_cuda.cu`.
A search of that kernel for the advantage domain returns nothing. It is external and it has to be,
or the device half of the engine does not exist on `main`.

**`natural_constants.py` needs a split.** `digit_engine.py` imports it, and so does `host_bench.py`.
What they use is entirely general: `pi_machin`, `pi_euler`, `PI_PREFIX`, `golden_angle`,
`harmonic_unit`, `displayed`. Those are the independent series that GRADE the engine. Without them
`digit_engine.py --check` cannot run, and an external repository whose own verification cannot run is
worth less than nothing.

The SHA-256 content in that file is two functions, `round_constants()` and `starting_words()`, which
recompute the published tables from cube and square roots of primes. They are the only part that
names the domain.

    external    the constants and the independent series, as natural_constants.py
    internal    the two SHA table functions, moved to a separate file

This is a real piece of work and it is a prerequisite instead of a detail.

## 3. The file list for `main`

    examples/proofing/series.py                 the recurrences, multiply passed in
    examples/proofing/digit_engine.py           host engine
    examples/proofing/device_engine.py          device engine
    examples/proofing/gpu_multiply.py           the NTT multiply
    examples/proofing/natural_constants.py      AFTER the split above
    examples/proofing/twiddle_proof.py          Proth certificates, proved twiddle order
    examples/proofing/twiddle_placement.py
    examples/proofing/four_step.py
    examples/proofing/proth_reach.py
    examples/proofing/digit_reach.py
    examples/proofing/host_bench.py
    examples/proofing/relation_search.py        integer relation detection
    examples/proofing/bbp_search.py
    examples/proofing/bbp_sweep.py
    examples/proofing/bbp_scaling.py            the precision^2.64 result
    src/bench/bench_ntt_cuda.cu                 the transform kernel
    src/scripts/build_ntt.ps1                   how to build it
    docs/twiddle-proof.md
    theory/theory/precision/                           main.tex, titlepage, chapter_twiddle_proof
    theory/preamble.tex, theory/macros.tex      layout the research paper needs
    LICENSE
    README.md                                   A NEW ONE. The current README describes the viewers.

Explicitly NOT on `main`: `exact_harmonics.py`, `precision_floor.py`, `precision_plot.py`. All three
derive anisotropic properties through Legendre columns, and anisotropy is internal.

## 4. The commands

Run from the repository root, one at a time, reading the output of each.

    # Name the current work internal. Renames the branch; touches no commit.
    git branch -m main internal

    # Start main over with no ancestor. The working tree is left alone.
    git checkout --orphan main

    # Nothing is staged yet: unstage everything the orphan checkout carried over.
    git rm -r --cached . 

    # Stage only the external set.
    git add examples/proofing/series.py examples/proofing/digit_engine.py \
            examples/proofing/device_engine.py examples/proofing/gpu_multiply.py \
            examples/proofing/natural_constants.py examples/proofing/twiddle_proof.py \
            examples/proofing/twiddle_placement.py examples/proofing/four_step.py \
            examples/proofing/proth_reach.py examples/proofing/digit_reach.py \
            examples/proofing/host_bench.py examples/proofing/relation_search.py \
            examples/proofing/bbp_search.py examples/proofing/bbp_sweep.py \
            examples/proofing/bbp_scaling.py \
            src/bench/bench_ntt_cuda.cu src/scripts/build_ntt.ps1 \
            docs/twiddle-proof.md theory/theory/precision theory/preamble.tex theory/macros.tex \
            LICENSE README.md .gitignore

    # Check what is about to be committed BEFORE committing it.
    git status --short

    git commit -m "Arbitrary-precision arithmetic, certified NTT moduli, integer relation detection"

## 5. Two things that can still leak after this

**An untracked file is one `git add .` away from tracked.** On `main` each internal file still sits in
the working tree, untracked. A `.gitignore` on `main` with the internal paths stops a future
`git add .` that would sweep them into a public branch. Write it before the first commit, and never
after.

**`git push --all` pushes `internal` too.** If both branches share a remote, one careless push
publishes all of it. Either `internal` never goes to that remote, or it goes to a separate private one.
A push of `main` by name each time, never `--all` and never `--mirror`, is the habit that makes the
mistake hard.

## 6. What this does not do

It does not remove the advantage work from anything already pushed. If a push ever put `main` on a
remote with the advantage work in it, that history exists wherever a fetch took it. A new orphan
`main` force-pushed over it does not recall the copies. That question is about what already left this
machine, and no local command answers it.
