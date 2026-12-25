# Directions the engine's own proofs already license

## Contents

1. [What is already proved](#what-is-already-proved)
2. [It can search a corpus it cannot read](#it-can-search-a-corpus-it-cannot-read)
3. [It can search for a pattern nobody wrote down](#it-can-search-for-a-pattern-nobody-wrote-down)
4. [It is correct on hardware that computes wrong](#it-is-correct-on-hardware-that-computes-wrong)
5. [Its own cost is the arrangement measurement](#its-own-cost-is-the-arrangement-measurement)
6. [The census matrix is a Gram matrix](#the-census-matrix-is-a-gram-matrix)
7. [Probe selection is a determinantal point process](#probe-selection-is-a-determinantal-point-process)
8. [The destroy rule is a rank test](#the-destroy-rule-is-a-rank-test)
9. [A plan that never touches the corpus](#a-plan-that-never-touches-the-corpus)
10. [What each of these would cost to be wrong](#what-each-of-these-would-cost-to-be-wrong)
11. [Sources](#sources)

## What is already proved

Three results carry all below. All three are proofs already, and none is a proposal.

Every probe is a necessary condition of an occurrence, any conjunction of probes loses no true
occurrence and the full compare removes the false survivors. The count is exact for any probe set.

The sift is therefore a sound filter and its errors are one directional. A discrepancy is always an
over-count, and a check can see it with no knowledge of the answer ([The sift](sift.md)).

A probe's agreement at shift `d` from a true occurrence is exactly a lag `d` self-agreement event in
the corpus. Let `A(d)` be the fraction of positions where the corpus agrees with itself at lag `d`. The
probability that a probe fails to refute a wrong alignment at shift `d` is then `A(d)`.

## It can search a corpus it cannot read

A probe compares `corpus[at + offset]` against `needle[offset]` and uses the result of an equality.
It never reads a value for any other purpose, never orders two symbols, and never indexes a table by
one.

So let `f` be any injective function on the alphabet. An application of `f` to each byte of both
the corpus and the needle keeps each equality and reverses none. Each probe returns what it returned
before, each survivor set is the same, and the count does not change. With `f` a keyed pseudorandom
permutation, the engine counts occurrences in a corpus that no operator of it can read. The needle
is unreadable to them as well.

The alphabet claim already bought this capability. [The sift](sift.md) states that the engine
indexes nothing and builds no table over the alphabet. It also states that a real-valued or
unenumerable alphabet costs nothing. An engine that never enumerates symbols cannot notice a
replacement of the symbols.

**We know the exact size of its leak, and that is the unusual part.** Two positions with the
same byte still have the same byte after `f`. The encoding hides values and keeps the equality
pattern. An observer learns the partition of positions into equal classes, and nothing finer. That
partition is the quantity `A(d)` measures. The leak of this construction is the statistic section 5
uses as a signal, and the engine can compute and report its own exposure.

## It can search for a pattern nobody wrote down

Nothing in the necessary-condition argument requires one side of a probe to be the needle. It
requires that an occurrence satisfy the probe.

Put both ends in the corpus. A probe that tests `corpus[at + o1] == corpus[at + o2]` asks whether the
window at `at` carries the same symbol at two of its own positions. A set of such probes specifies a
pattern by its internal equalities alone. They say which positions must agree, with no statement about what
they must agree on. Any window that matches that partition satisfies each probe. The filter stays
sound and the count stays exact under the same argument.

The search target becomes a shape. `abcabc` and `xyzxyz` satisfy the same equality pattern, and so
does any string of that form over any alphabet. This is the parameterized matching problem, and the
engine reaches it without new machinery because its primitive was equality all along.

That finds repeated structure with substitution, and source code copied with new names for the
identifiers. It also finds tandem repeats in a sequence, and the internal structure of the output of a cipher. The
verifier changes, since a full compare against a needle is the wrong final test when there is no
needle. Its replacement is a direct check of the partition on the windows that survive.

## It is correct on hardware that computes wrong

A weaker necessary condition may replace any probe, and the count stays safe. The weakest one is
the probe that always agrees. A plan of those is the empty plan, which sends each alignment to the
full compare and returns the exact answer at max cost.

A probe implementation whose errors run only toward agreement is thus sound. Take a comparator that
returns agreement when it is uncertain, or a memory that sometimes reads a stale byte toward a match.
Take a voltage-starved ALU with the same bias. Each costs full compares, and none costs an
occurrence. The requirement is a biased failure mode. Reliability is never necessary, and an engineer
can build a comparator to fail in the safe direction by design.

The converse is the thing to guard. An error toward disagreement silently drops a true occurrence,
the single failure that this engine does not otherwise have. The design rule follows. Each component
of a probe must permit an audit of the DIRECTION of its errors. The sound filter argument survives
unreliability in that one direction alone.

## Its own cost is the arrangement measurement

[The sift](sift.md#the-kernel-picks-its-own-engine-and-grades-its-choice) records a blindness in the dispatcher. Collision entropy is permutation invariant, and
cannot see an arrangement. A period-16 counter thus reads 4.0 bits, and the dispatcher calls a
perfectly structured corpus memoryless. The note states that a read of arrangement needs another
quantity. `orior_anchors_for` supplies one only where the repeat period of the corpus is on record.

The engine already measures that quantity and reports it in another column.

Take a short-circuit conjunction of `k` probes, each of which agrees on a wrong alignment with
probability `q`. It reads `(1 - q^k) / (1 - q)` bytes per alignment in expectation. The bench prints
reads per alignment. The inverse of the expression recovers `q` from a number already on the page.

Now take the prediction. Under a memoryless source the agreement probability is the collision
probability, `q = 2^-H2`, from the histogram that the dispatcher already builds. Thus there are two
estimates of one quantity: one predicted from the histogram, one measured from the clock. The
histogram is permutation invariant and the measurement is not, because the measurement is an average
of `A(d)` over the shifts the search actually visits.

**The gap between predicted `q` and measured `q` is arrangement information. It is the quantity
that [The sift](sift.md#the-kernel-picks-its-own-engine-and-grades-its-choice) asks for.** A permuted corpus has an identical histogram and a different
measured `q`. The period-16 counter reads `2^-4` predicted and close to 1 measured, the largest gap
the statistic can show.

It costs nothing. The run already collects both numbers, and the second one is the reads column of
a table that people now read as a performance result.

## The census matrix is a Gram matrix

This section changes the planner, and it starts with a fact that needs a check, and not an
assumption.

Write each corpus position as a one-hot vector over the alphabet: `x_i` has a single 1 in the
coordinate for `corpus[i]`. Then `corpus[i] == corpus[j]` exactly when the inner product of `x_i` and
`x_j` is 1, and it is 0 otherwise. So

```
A(d) = (1/n) * sum over i of <x_i, x_{i+d}>
```

which makes `A` an autocorrelation of a vector-valued sequence. A function of that form is positive
semidefinite. For any offsets `o_1 ... o_k` the matrix `M` with `M_ij = A(o_i - o_j)` is positive
semidefinite. It is a Gram matrix, and its entries are counts over a shared denominator.

Write `C` for the same matrix before the division. `C_ij` counts the positions where the corpus agrees
with itself at lag `o_i - o_j`. `C` is an integer matrix.

## Probe selection is a determinantal point process

A determinantal point process assigns a subset `S` probability proportional to `det(M_S)`. It is
the standard construction to select a set whose elements are not redundant with each other.
Determinantal processes discourage redundant elements and favor spread-out, repulsive selections.
That restates the purpose of a probe set.

Under the Gram matrix above, `det(M_S)` is the squared volume that the corpus embeddings of the
probe positions span. It is zero when they are linearly dependent, the fully redundant case, and
largest when they are as independent as the field allows. So:

**The probe set that maximizes `det(C_S)` is the least redundant set. It is the mode of a
determinantal point process whose kernel the census already contains.**

Two classical facts make this more than an analogy. The marginal gain of a probe `p` added to a set
`S` is `det(C_{S+p}) / det(C_S)`, the Schur complement of `p` against `S`. Statistics calls it
the *leverage score*, and the graph Laplacian setting calls it the effective resistance. A sample by
effective resistance is exactly how spectral sparsification builds a small subgraph. That subgraph
keeps each cut of the original within a factor, and each undirected graph admits such a sparsifier
with a near-linear number of edges. A greedy descent that scores candidates by determinant runs the
sparsification rule, and the approximation guarantees of that literature attach to it.

**And the arithmetic is integer.** `C` is a matrix of counts. Its determinant is an integer, exact
by fraction-free Gaussian elimination in the tree's own limb arithmetic, with no float anywhere. The
ban of the tree on computation libraries does not bite here, because the construction was never
floating point to begin with.

This also subsumes the Sidon set proposal. A Sidon set maximizes the distinctness of pairwise
differences, a combinatorial proxy for a spread of the probes across lags. The determinant is the
same objective, measured against the actual field and not assumed. It answers with the field's own
counts.

## The destroy rule is a rank test

The destroy rule fires when the best candidate leaves the truthy population exactly as it found it.
In the determinant picture, a probe that prunes nothing contributes no volume. The determinant
does not grow and the marginal `det(C_{S+p}) / det(C_S)` is at its floor. The rule is a rank
deficiency test, and the determinant is its quantitative form. The rule reports a Boolean. The
determinant reports how far from redundant each candidate is.

**The two are not identical, and this page has to state the difference.** A probe that prunes
nothing is a logical implication: each alignment that survives `S` also survives `p`. A probe with no
volume is a linear dependence. Linear dependence relaxes the Boolean condition, and does not match
it. Thus a determinant can be positive where the destroy rule still fires. The determinant is a
surrogate in closed form, and the destroy rule stays the exact test.

That is the right division of labor. The determinant predicts redundancy before it costs anything.
The destroy rule catches what the prediction missed, and the gap between them is measurable.

## A plan that never touches the corpus

The header states the plan cost as a worst case, and does not measure it. `orior_steer_sweep_probes`
performs about `wanted * needle_len^2 * max_length^2 * alignments / sample_stride` byte comparisons
at worst, which exceeds the scan it plans for on any but a short needle
([`orior_descent.h:325-332`](https://github.com/dstroy0/orior/blob/main/includes/compute/instrument/orior/orior_descent.h#L325-L332)). That is the engine's
sharpest open cost problem, and the determinant removes its dominant factor.

The score of a candidate today walks the alignments. A score by determinant walks a `k` by `k`
integer matrix, where `k` is at max `ORIOR_STEER_ANCHORS`, which is 4. The census that collects `C`
touches the corpus once, and the plan never touches it again.

| | corpus touched by the plan | per-candidate cost |
|---|---|---|
| survivor scoring, today | once per candidate | alignments / sample_stride |
| determinant scoring | never | a 4 by 4 integer determinant |

The census pass that collects `A(d)` for the needed lags is one pass over the corpus, the same order
as a single scan. Everything after it is arithmetic on counts.

**The falsifiable claim, stated so that it can fail.** A probe set chosen by determinant reads no
more bytes per alignment than the set chosen by survivor scores, on the same field. Its plan pass
does not scale with the alignment count. If the determinant set reads measurably more, then the
linear relaxation loses what the Boolean test keeps. The result would then be that survivor scores
carry information that the Gram matrix does not. That outcome is worth as much as the other one, and
costs one bench.

## What each of these would cost to be wrong

No section above changes the count, because no section alters what a probe is. The encoding
section applies a bijection to both sides. The pattern section replaces the needle with a partition,
and replaces the verifier to match. The hardware section weakens probes in the sound direction. The
three Laplacian sections change only the choice of probes. Each one of them sits inside the
necessary-condition family, and the worst outcome of any of them is a slower search.

Two of them could be wrong as CLAIMS, and not as code: section 5 and section 9. Section 5 asserts
that the gap between predicted and measured agreement reads arrangement. That fails if something
other than agreement probability dominates the measured reads column. Section 9 asserts that the
determinant is a useful surrogate. That fails if the relaxation discards what the planner needs.
Both are one bench each, and their author wrote both for a check, and not for agreement.

## Sources

Nothing in sections 6 through 9 originates here. Read state: each entry comes from knowledge and
from the listed search results, with no paper read in full for this document. A check matched the
bibliographic fields against those results, and the page gives no theorem numbers, by design.

**Gustav Kirchhoff**, 1847, for the matrix-tree theorem: the number of spanning trees of a graph is a
cofactor of its Laplacian. A determinant counts the structures, and that is the oldest instance of
the move section 7 makes.
<https://people.orie.cornell.edu/dpw/orie6334/Fall2016/lecture13.pdf>

**Odile Macchi**, *The Coincidence Approach to Stochastic Point Processes*, 1975. Determinantal point
processes, first a model of fermions in optical beams. The determinantal process is the repulsive one,
and the permanental process is the attractive one. Repulsion is the property that section 7 wants: a
determinantal process discourages redundant elements by construction, and not by a later rule.

**Daniel A. Spielman and Nikhil Srivastava**, on sampling edges by effective resistance, and
**Joshua Batson, Daniel A. Spielman and Nikhil Srivastava**, on sparse sums of positive semidefinite
matrices. Each undirected graph admits a sparsifier that keeps each cut within a multiplicative factor,
with a near-linear number of edges. The greedy determinant score of section 9 is that
sampling rule, and their guarantees are what a scored descent would inherit.
<https://arxiv.org/pdf/0808.4134>, <https://arxiv.org/pdf/1107.0088>

**Salomon Bochner**, for the theorem that a positive definite function is the transform of a positive
measure. That is the general form of the fact that section 6 shows directly. An autocorrelation is
positive semidefinite, and the census matrix is thus a Gram matrix.

**Simon Sidon**, 1932, and **Paul Erdős and Pál Turán**, 1941, for `B2` sets, whose pairwise
differences are all distinct. **James Singer**, 1938, for perfect difference sets. These are the
combinatorial ancestors of the argument for a spread of probes, and section 7 replaces them with a
measurement against the field.

**Edwin T. Jaynes**, *Information Theory and Statistical Mechanics*, Physical Review 106(4), 1957,
pages 620 to 630, and the sequel at 108(2), 1957. The max entropy principle under this whole
tree. It is also the reason that a determinantal process is the right object: it is the max entropy
distribution with prescribed marginals and negative correlation.

**Robert S. Boyer and J Strother Moore**, 1977, and **R. Nigel Horspool**, 1980, for the shift rules
that skip alignments and do not read them. This engine visits each alignment by construction, and no
figure in these documents compares its reads against theirs.

Further reading used for the determinantal material:
<https://arxiv.org/pdf/2204.02570>, <https://arxiv.org/html/math/0204325v1>

**Author:** dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
