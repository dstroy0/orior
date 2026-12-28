---
hide:
  - navigation
  - toc
---

<div class="orior-hero" markdown>

<div class="orior-title" markdown>

# orior

A unified computational foundation.
{ .orior-lede }

</div>

Orior finds the pattern in anything, from a crystal to a language to a file. It compares the thing with a shuffled copy of itself, and the pattern is what the copy lost. Every number is exact, with nothing rounded, guessed or trained.

[Setup](setup.md){ .md-button .md-button--primary }
[The algorithm](method.md){ .md-button }
[The engine](engine.md){ .md-button }
[The transpiler](https://github.com/dstroy0/verto/blob/main/docs/gnascor.md#the-transpiler){ .md-button }
[Kolmogorov Complexity filetypes](engine.md#the-files){ .md-button }
[Areas of research](research.md){ .md-button }

</div>

## Where to go

<div class="grid cards" markdown>

-   :material-play-circle-outline:{ .lg .middle } __[How to use it](usage.md)__

    ---

    Setting up the engine to solve your problem

-   :material-code-braces:{ .lg .middle } __[The engine/transpiler's language:<br>gnascor](https://github.com/dstroy0/verto/blob/main/docs/gnascor.md){ .orior-stacked }__

    ---

    The query protocol for the ruleset L*, relational gsm, higher order language g formats, constructs, and file definitions

-   :material-filter-variant:{ .lg .middle } __[The sift](sift.md)__

    ---

    No arrangement of anchors can lose a true occurrence

-   :material-check-decagram:{ .lg .middle } __[Why the count is exact](ENGINE_PROOF.md)__

    ---

    The proofs that every set returns their exact count, and self-terminates

-   :material-book-open-variant:{ .lg .middle } __[Where to start reading](research_papers.md)__

    ---

    Theory & Research

-   :material-account-voice:{ .lg .middle } __[The conditions of use](condition_of_use.md)__

    ---

    Be excellent to one another

</div>

## Quick start

From a fresh clone, at the repository root:

```sh
utils/maint/engine/build_engine.sh                                  # the C engine: configure, build, run the graders
examples/any_corpus/build_any_corpus.sh collision_entropy README.md  # a reading that knows nothing about its corpus
examples/crystallography/build_crystallography.sh proof_positive_control  # the positive control, against published cells
sh utils/maint/texbuild/build_theory.sh                             # the research papers
```

## What is here

Nothing here asks for belief. Each result is traceable, and each validated measurement had a chance to fail and did not. Each claim that the work took back stays in its workbook. The majority of the parts of this work are old, and named as such. What sets this work apart is their arrangement in orior. The tool glues them together in exact arithmetic with no exceptions, even where the original authors allowed them or had no vector calculus.

<div class="grid cards" markdown>

-   :material-infinity:{ .lg .middle } __Exact integers, from end to end__

    ---

    No rounding. No exceptions. Arbitrary precision throughout. No value is too large. A value too wide for its word is refused on compilation. A tie is broken by name, never by noise. Pi to ten million digits, checked against a second series that shares no arithmetic with the first, is a test the engine runs on itself.

    [:octicons-arrow-right-24: The engine](engine.md)

-   :material-chart-bell-curve:{ .lg .middle } __The pattern is what a shuffle destroys__

    ---

    Retain the same pieces, shuffle their order, and the shuffled copy is the baseline. Whatever the shuffle wipes out is the pattern. A filter built from any part of a pattern never misses a true match, and every match is still checked in full.

    [:octicons-arrow-right-24: The algorithm](method.md)

-   :material-cube-outline:{ .lg .middle } __Any number of dimensions, the same memory__

    ---

    The filter retains one bit for each place a match could start. Its memory doesn't grow with the alphabet or with the number of dimensions, and one formula gives its cost for anything from a line to an eight dimensional cube.

    [:octicons-arrow-right-24: The sift](sift.md)

-   :material-layers-triple:{ .lg .middle } __Exact steps joined ahead of time__

    ---

    A chain of exact steps is combined into one program before any data arrives, and runs on the device as one. It does the same work. It saves the time between the steps.

    [:octicons-arrow-right-24: The stack](https://github.com/dstroy0/orior/blob/main/theory/workbooks/engine/vertical_time_compression.md)

-   :material-package-down:{ .lg .middle } __Compression bounded by the noise of the camera__

    ---

    No program can compute Kolmogorov complexity, and nothing here claims to. On 25 volumes of cell tracking images, the noise of the camera means no file can get below 38.9 percent of the raw size. The engine gets to 42.0 percent.

    [:octicons-arrow-right-24: Compression](https://github.com/dstroy0/arto/tree/main/theory/workbooks/compression)

-   :material-chip:{ .lg .middle } __One program at every width__

    ---

    A program built only from sums, products, exclusive or and AND gives the same answer at every word width. The code writer turns it into PTX, C or SASS. When it doesn't know one of the rules of a target part, it asks the part. For the binary lambda calculus, two exact bounds put Chaitin's Omega below one eighth, and its first two bits are proved.

    [:octicons-arrow-right-24: Two crystals](https://github.com/dstroy0/orior/blob/main/theory/workbooks/engine/two_crystals.md)

-   :material-eye-outline:{ .lg .middle } __Laplace's demon, and its bill__

    ---

    In practice, a boundary can rule things out but can't predict them. An exclusion is permanent and costs nothing. Each finer level of detail costs exponentially more precision. Nothing forbids prediction in principle. It just has that bill.

    [:octicons-arrow-right-24: Thought experiments](https://github.com/dstroy0/orior/tree/main/theory/thought_experiments/orior)

-   :material-clock-outline:{ .lg .middle } __What an input no longer reaches is a clock__

    ---

    In SHA-256, by round seven there are 214 of 256 positions that no input bit can reach. By about round 30 of 64, every position is reached. Nothing here claims a weakness in SHA-256.

    [:octicons-arrow-right-24: Instruments](https://github.com/dstroy0/orior/tree/main/theory/theory/instruments)

-   :material-arrow-expand-all:{ .lg .middle } __Precision spread__

    ---

    Start with a few numbers known to enough digits, and every quantity an exact identity can reach from them comes out to the same number of digits. Two starting numbers, the square roots of 2 and 3, give 2,230,148 exact square roots up to 10^800.

    [:octicons-arrow-right-24: Precision](https://github.com/dstroy0/orior/tree/main/theory/theory/precision)

</div>

## What came back

<div class="orior-stats">
<div><strong>453 of 453</strong><span>crystal edges that match the published value exactly, as whole numbers, with no tolerance</span></div>
<div><strong>0 missed</strong><span>out of 9,396,207 true matches in byte strings, and out of 213,840 across one to eight dimensions</span></div>
<div><strong>1 of 200</strong><span>random borders did as well as the dialect border it found without ever seeing the labels</span></div>
<div><strong>383 of 383</strong><span>subtraction games where it found the right Grundy period</span></div>
<div><strong>13 to 22 times</strong><span>faster when seven hundred steps run as one combined program, with every record identical</span></div>
<div><strong>792</strong><span>exact numbers are enough to hold 100 quantum bits that are all 0 or all 1 together</span></div>
</div>

## What it does not claim

- It doesn't compute Kolmogorov complexity. It puts an upper limit on the complexity of a file when it actually writes the file smaller. For that it uses its own categories of noise in the set N\*, and lossless compression in exact integers modeled on JPEG 2000.
- It doesn't claim any weakness in SHA-256. A measurement of where SHA-256 is uneven matters for one reason. It shows the deformation of the field, once we know the bits that carry the largest change.
- It can't hold every quantum state in a few numbers. A state as plain as 100 quantum bits all 0 or all 1 together fits in 792 numbers, and a general state of 100 quantum bits still needs 2^100. It can run an operation on a file that represents the state. That is a continuous, error-corrected transform over a window that slides, in exact integers of any number of limbs and bits. The file bus is as wide as the machine allows, and stays within the max register width. A definition of the platform and its register width supports a wider register that no hardware has yet; [`embedded_types`](https://github.com/dstroy0/orior/blob/main/deps/embedded_types) holds every platform switch for types.
- It isn't a model, and it has no training. The engine is a search algorithm, and the transpiler uses binary relations and several algorithms. There is no neural network and no weighting.
- Other people found some results first. Where we know that, the page names the published work. I'm autistic and I work this out as I go. I name prior art when I read it. If you see prior work that the page does not cite, please tell us, and the page will cite it.
- The thought experiments are ideas whose experiment nobody can build as written. They stay apart from the results, and none of them is one.
