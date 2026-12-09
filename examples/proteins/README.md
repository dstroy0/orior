# Proteins

**Purpose:** Read a deposited protein through the ladder to a checked answer. The check is a rule
that somebody else published, and applied to the same deposit before this instrument existed.
**Scope:** `examples/proteins/`

| stage         | script                                 | what it answers                                               |
| ------------- | -------------------------------------- | ------------------------------------------------------------- |
| `1_represent` | `protein_bonds.py`, `protein_chain.py` | what the reader retains and what it threw away                  |
| `2_partition` | `protein_dimension.py`                 | what the dimension count reads off a real structure           |
| `3_reference` | `what_a_shuffle_reaches.py`            | how much of the favored fraction a shuffle also reaches       |
| `4_measure`   | `outlier_rate_from_the_rules.py`       | what the rules return, with no answer key                     |
| `5_sift`      | `protein_domain.py`                    | how far the anchor cascade survives on a real cloud of points |
| `6_oracle`    | `published_outlier_rate.py`            | whether it matches what wwPDB published for the same deposit  |

The subject was at three of the six stages: represent, partition and sift. It had no reference, measure
or oracle. The crystallography subject next door says why that gap mattered. Each control in this
work until the crystals was a memoryless process. A memoryless process shows only that an
instrument does not invent structure. It cannot show that an instrument finds structure that is
present.

The protein case is exactly where that bit. This work reported a protein as unstructured twice.
Nothing here could tell an instrument that stayed silent on real structure from one that worked.

Crystallography closed that for crystals by reading against a published cell edge. These three
stages close it for proteins, against a rule that is closer to the ideal than a single number is.

## Why this subject can carry a positive control at last

A crystal's periodicity has a publication because somebody measured the cell and wrote the edge
down. A protein has no single published number of that type, and thus the subject sat with no
oracle. The Ramachandran rules are what it has instead, and they suit it better than an edge.

Two backbone torsions, phi and psi, place each residue on a plane. The Richardson laboratory's
Top8000 percentile contours say what fraction of a large, clean reference of real proteins sits at
each place on that plane. The wwPDB validation pipeline scores each deposit against those contours,
and publishes the outlier percentage for each entry. So both halves of the check are somebody else's
work. The rules come from thousands of refereed models. The pipeline computed and published the answer
per entry before this instrument read a single atom.

The reading here never sees where an atom is. It takes only the two torsions of each residue. A torsion
does not change when the whole molecule moves or turns. A protein's fold does not live in its
coordinates, which carry a position and an orientation that the fold does not have. The torsions hold
it, and the rules cover them.

## Where an irrational is unavoidable, named and not buried

Crystallography needs no tolerance: a lattice displacement lands on an occupied place or it does
not. A protein does not allow that read. A torsion is an `atan2` of the backbone geometry, an
irrational that the deposit never wrote. The rules come on a grid of two degrees, and not as a
formula. So there is a quantum here. The rule is to take it from the reference, and not to pick one.

`representation.structure.protein.phi_psi` computes each torsion as exact integer terms. All of
it is cross and dot products of integer coordinates. It passes back the two integers whose ratio is
the angle, and never takes the `atan2`. `ramachandran_rules.angle` takes the single irrational step
once, in decimal and to forty digits. That is forty orders of magnitude under the two-degree grid of
the answer.

The precision decides nothing. The grid is the only quantum in the reading, and it is the Richardson
laboratory's, not this work's. The favored and allowed cutoffs are MolProbity's own numbers. `ramachandran_rules.CONTOURS`
names them, and each stage that applies them prints them.

Measurement fixes the sign of the torsion, and not an assertion. With the IUPAC sign, the corpus
reproduces each deposit's published outlier rate. With it negated, each structure reads as its own
mirror image, and almost nothing agrees. Stage six is what settled it.

## What the stages found

**Stage four** reads the rules with no answer key. A well-refined deposit sits almost entirely in
the favored regions, the prediction, since the rules came from exactly such models. The reading is
the favored fraction and the outlier fraction, said plainly, for stage six to check.

**Stage three** deletes the pair, and asks how much of the favored fraction survives. A
permutation of psi against phi keeps both marginal angle distributions exactly. It destroys only
which psi went with which phi. On each structure the favored fraction falls by ten to sixteen
points. The favored regions are diagonal ridges on the plane, and not a rectangle. A phi from a helix
put beside a psi from a sheet lands between them, where the reference is thin.

That gap is the fraction of the reading that rests on the pair: the secondary structure. A uniform
draw of angles gives the flat background, about a sixth of the plane. That is how much a structure
with no preference at all would reach. On each entry, live sits well above the shuffle, and the
shuffle well above the flat floor.

**Stage six** is the positive control the subject lacked. It draws 1000 proteins at random from
each X-ray entry in the open Protein Data Bank. It recovers each one's outlier rate from the torsions
alone, and compares it to the rate that wwPDB published for that entry. The archive is open and has
no key, as the Crystallography Open Database does. That let crystallography build its control. The
draw has a seed, and so it repeats.

The corpus is random. A sort by resolution, with the top taken, was the wrong control. The
best-resolved structures are almost all zero outliers. An instrument that only ever answered zero
would pass. A random protein spans the whole quality range, and carries published rates from zero to
several percent. The test is to reproduce that spread.

**Of 1000 random proteins graded, 535 land on the published outlier rate exactly, and 149 more
within a single residue: 684 of 1000 agree to within one residue.** That is lower than a sorted
corpus reaches, and it should be. The disagreement tracks resolution, cleanly and in one
direction:

| resolution      | within one residue |
| --------------- | ------------------ |
| 1.0 A           | 42 of 46 (91%)     |
| 1.5 A           | 164 of 205 (80%)   |
| 2.0 A           | 304 of 410 (74%)   |
| 2.5 A           | 113 of 204 (55%)   |
| 3.0 A           | 50 of 91 (55%)     |
| 3.5 A and worse | 11 of 44 (25%)     |

At the resolution that places the backbone to a fraction of an angstrom, the reading reproduces the
published rate almost each time. Where the coordinates are uncertain, the two counts diverge. And the
divergence has a direction: of the 316 misses, 299 count more outliers than wwPDB, and not fewer.

The reading does not find structure that is absent. It scores residues that the pipeline's own count
leaves out. It does so more often exactly where the model is least certain. Nobody tuned anything to
reach this. The contours and cutoffs are MolProbity's, the corpus is a seeded random draw from each
X-ray protein entry, and the sweep ran once through.

The agreement is not exact equality on each structure, and it never could be. Where the two
disagree, the direction is the finding. This reading counts residues as outliers that the pipeline's
own count does not, and almost never the reverse.

The angle is not in dispute, since the decimal `atan2` agrees with a double to fourteen places.
What differs is which residues each side scores at all. Chain ends, alternate locations and
residues at a break are counting conventions, and the last residue of disagreement lives there. The
geometry is exact; the residue bookkeeping is the tolerance, and it is small and named.

## The engine boundary this subject was careful about

The crystallography subject records two wrong builds of itself. First it was a separate reader under
`data/`, which implemented again a parse that the engine already did. Then it was a scratch script
that fixed one measurement. That left the bound it came from in the base primitive, for each other
domain.

This subject keeps to the corrected shape. The reusable reader, the exact-integer torsion, is one
function in the engine, `representation.structure.protein.phi_psi`. It is additive, and domain-blind
about all except that a protein backbone is `N`, `CA`, `C`. The Ramachandran rules are reference
data and not a reader. They live beside the examples in `ramachandran_rules.py`, exactly as the
crystallography oracle keeps its COD fetch in the example and not the engine. Nothing here
reimplements the backbone parse, and no bound sits under the engine to charge the next domain
that reads through it.

## The families the corpus falls into

A ladder stage reads one deposit. `derive_family_rules.py` reads the whole cached corpus at once. It
asks whether the proteins group by their own Ramachandran signature. That is the two-degree grid
occupancy of each deposit, coarsened to the resolution that a null supports. It writes each group's
quirks to `family_rules.py`, beside the Ramachandran rules. That file stays out of the engine, as the
oracle keeps its archive fetch in the example.

Three controls hold the grouping, and the generator carries all three:

- A null sets the grid resolution. A protein of a few hundred residues cannot fill the 32400 cells
  of a two-degree grid. At that grid its signature is sampling noise, and a residue-count-matched
  random draw reaches the same distance from the corpus. `resolution_sweep` reports where a live
  signature sits farthest above that null, and the committed grid is ten degrees. The sweep prints
  on every run.
- A gap statistic sets the number of families. It is the gap statistic of Tibshirani 2001, against a
  reference uniform over the data's own PCA box. A count stays only where the live dispersion falls
  below what a structure-free reference of the same shape reaches.
- A positive control gates the write. Before the emit of any family, the same pipeline runs on
  synthetic proteins built from four planted archetypes. If it does not recover that split,
  `derive_family_rules.py` errors, and writes no ruleset. A group found by a method that cannot find a
  known one means nothing.

With the control passed, the corpus shows a near-continuum. The gap continues to improve as the
count rises, with only a weak first peak. The families are soft partitions of a helix-rich to
sheet-rich continuum, and their labels say so. The committed `family_rules.py` records ten families
over 10280 deposits, 10267 of which carry a usable signature, at the ten-degree grid. Each family's
`quirks` is the set of grid cells where it sits more than the whole corpus does. Each cell carries
(cell, family fraction, corpus fraction, excess), with the largest excess first.

A generator writes `family_rules.py`. Its header says so, and names `derive_family_rules.py` as its
author. It is a table of reference data. It exposes `FAMILIES` and `cell_of(phi_degrees,
psi_degrees)`, and a caller can place a residue on the grid of the families. Nothing in the engine
depends on it.

```
python examples/proteins/derive_family_rules.py
```

The derivation reports the sweep, the positive control and the gap statistic over every `pdb_*.txt`
under `build/corpora`, which the oracle and `build_corpus.py` populate; add `--write` to regenerate
`family_rules.py`. Run `build_corpus.py` first if the corpus is empty.

## Running one

```
python examples/proteins/4_measure/outlier_rate_from_the_rules.py
python examples/proteins/3_reference/what_a_shuffle_reaches.py
python examples/proteins/6_oracle/published_outlier_rate.py 1000
```

The oracle takes the count of proteins to grade, 1000 by default. It draws from a seeded shuffle of
each X-ray protein entry. A smaller number is a prefix of the same corpus, and a larger one extends
it. The draw is the same on each machine. The corpus is a target to reach, and not a slice off the
top. The oracle skips an entry with no PDB-format file or no published number, and draws the next id,
until the target grades.

Stages three and four read the six curated structures in
`representation.structure.protein.WANTED` and cache them under `build/corpora`. The oracle fetches
its coordinate files and its published numbers from the open RCSB mirror of the Protein Data Bank.
That needs no account or key. It caches all under `build/corpora` and `build/rama`, and a second run
costs the archive nothing. One fetch from the Richardson laboratory's public repository gets the
reference contours, and the cache keeps them beside the rest.

The rules are not this work's. The Richardson laboratory publishes the Top8000 Ramachandran contours
at <https://github.com/rlabduke/reference_data> under CC BY 4.0. They are the same contours that
MolProbity and wwPDB validation score against.

**Author:** dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
