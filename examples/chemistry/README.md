# Chemistry

**Purpose:** Read the basic unit and the rule the orior way, with the primitives already in the
tree. Valence is a necessary condition, and the bond length is an oracle.
**Scope:** `examples/chemistry/`

| stage         | script                                        | what it answers                                                                                                  |
| ------------- | --------------------------------------------- | ---------------------------------------------------------------------------------------------------------------- |
| `1_represent` | `build_molecules.py`                          | building a molecule as atoms and bonds, and that a formula does not fix a molecule                               |
| `3_reference` | `two_nulls_two_questions.py`                  | which null the octet departs from, and which it does not                                                         |
| `4_measure`   | `a_histogram_cannot_see_structure.py`         | what a histogram measure reads of a molecule, and what it cannot                                                 |
| `4_measure`   | `a_single_period_cannot_see_a_growing_one.py` | why a single-period reader misses a growing recurrence, and why the boundaries must be supplied                  |
| `5_sift`      | `valence_is_a_necessary_condition.py`         | whether the octet errors on no real molecule and prunes the rest, and whether a shuffle of the same atoms loses it |

Stages two and six are not present yet, and stage four is present only in the readings that need no geometry. The reason is a boundary instead of an omission.

## The stages here run on what exists

Stage one builds molecules. A molecule is a set of points with values. Each atom is a point with its
element. Each bond is the vector between two of them.

`build_molecules.py` builds the
connectivity: a catalog of named molecules as atoms and bonds and their orders. It does not place the
atoms in space. A bond's magnitude is its length, and a length is an oracle fact that is not in yet.
The stage builds the molecular graph, and leaves the geometry to stage six.

The octet is the gate on the catalog. It catches a mis-built bond. Its reading is that a formula does
not fix a molecule: ethanol and dimethyl ether are both C2H6O, and both close. The formula is a label
and not the structure. It holds only chemistry's own valence layer. It runs before the element ledger
lands, and transcribes no element identity.

Stage three grades the null. A departure is only as good as the background of its read.
`two_nulls_two_questions.py` draws two, and each deletes a different property. A permutation of which
element sits on which site deletes the element-to-site match. The octet departs from it: the real
molecule closes, and most permutations do not.

A rewire that keeps each degree deletes the connectivity, and holds each atom's degree at its valence.
The octet does not depart from it at all. It closes on each rewire, the self-bonded graphs that are not
molecules included. So the octet carries which element sits where, and nothing about which atoms join.
To tell one isomer from another is a measure question, and not a valence question.

Stage four measures, and it measures a limit. Collision entropy reads the atom counts alone, and is
permutation invariant.

`a_histogram_cannot_see_structure.py` shows that a molecule and any rearrangement
of its atoms carry the identical value to machine precision. The two isomers read the same number. A
histogram reads the formula, and stops there. The sift gets the arrangement, and a geometry that the
bond-length oracle carries gets the choice among isomers. This is the measure that composition is not
structure, and it needs no coordinate to make the point.

The second stage-four reading is a different measure with a different limit.
`a_single_period_cannot_see_a_growing_one.py` reads a recurrence two ways. The engine's
`measure.periodicity` finds one period, and scores a candidate against its own multiples.
`reference.periodic` builds the phase background at that period. Both fix a single period. A periodic
property along Z is not one period, because the shell lengths 2, 8, 8, 18, 18, 32 grow.

The single-period reader goes flat on the recurrence that grows, while a reader given the boundaries
departs. Those boundaries are a supervised partition, ground truth from outside the sample. They come
from the element ledger, and not from the sequence. The sawtooth here is synthetic, and writes no
element data. The ledger supplies the real sequence and its boundaries.

Stage five is the sift. The proposition is domain blind: any subset of a pattern's points is a
necessary condition. No selection rule loses a true occurrence, and the converse fails; a
check confirms each survivor. Valence is that proposition in chemistry. Each atom of a real molecule
closes its octet. The octet errors on no molecule and prunes arrangements, and the error is one
directional.

That runs today with `reference.shuffles` for a drawn null, and needs no new engine part.

The script reads two routes and shows them able to disagree. The per-atom octet is the strong one. The
handshake sum says that the valences add to twice the bond count. It is weaker, and passes on a
mis-wired peroxide that the octet errors on.

The script carries a positive control: eight real molecules that close each atom. It carries a
negative control: arrangements that the octet must error on. A pass proves only a yes, until the
script declines something that it should decline.

A permutation of which element sits at which atom, over the same bond graph, draws the null. Most
permutations put an element where its valence does not fit the degree. The real assignment sits above
the band that the shuffles occupy. No number here is a value; each is a departure from that band.

## Why the other stages wait

They wait on a boundary that the engine holds. The element ledger is the atomic structure. That is the
proton count, the electron set, and the Pauli behavior behind the shell counts and the periodic
recurrence. The atomic-structure subject writes it once, in a shared `representation/atom` home.
Chemistry consumes it and does not transcribe it. A second element table is a second source of truth
for a fact that chemistry did not establish.

Stage two, and the geometric measures of stage four, need a molecule reader in
`representation/structure`, beside the protein and crystal readers. It imports that ledger, and places
atoms as points in space. Stage six needs `oracle/chemistry`: the bond lengths stored as facts, apart
from the language family trees. The oracle README already reserves a directory for it.

Stage one above stops at the connectivity for exactly this reason. The coordinate that a stage-two
reading needs is a bond length, and a bond length is that oracle. Those additions need coordination, and
they are not this subject's to write alone. Until they land, the other stages would be transcriptions of
the plan.

`theory/theory/chemistry` states what each stage will do, and the predictions of each, before the
readers exist. It uses the design-only posture of the exact-arithmetic chapter of the image-transforms
research paper.

## Running one

```
python examples/chemistry/1_represent/build_molecules.py
python examples/chemistry/3_reference/two_nulls_two_questions.py
python examples/chemistry/4_measure/a_histogram_cannot_see_structure.py
python examples/chemistry/4_measure/a_single_period_cannot_see_a_growing_one.py
python examples/chemistry/5_sift/valence_is_a_necessary_condition.py
```

Not one reads a file or reaches a network. The molecules and their valences are in the scripts, as
a bond map that is chemistry's own layer and not the element ledger. The periodic example's sequence
is a synthetic sawtooth with arbitrary segment lengths, and not the shell counts.

**Author:** dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
