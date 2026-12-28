# Molecules

**Purpose:** Read how atoms assemble from the atomic properties alone. Detect which molecular formulae can carry a valence structure. The bond count of an atom is a vector magnitude off its outermost shell, an integer with no tolerance. It dictates the assembly, and gates the legal from the illegal.
**Scope:** `examples/molecules/`

| stage         | script                               | what it answers                                                                             |
| ------------- | ------------------------------------ | ------------------------------------------------------------------------------------------- |
| `1_represent` | `assembly_from_atomic_properties.py` | the bonds an atom forms, read off its shell, and the assembly they dictate                  |
| `1_represent` | `build_legal_molecules.py`           | build the molecules the valence rules allow, ten thousand and more, from the ledger         |
| `6_oracle`    | `legal_against_a_wide_set.py`        | whether a formula can carry a valence structure, tested against ten thousand real molecules |

The other stages do not exist yet. This subject reads the count. The measured side of a bond is its length, its angle and its energy. That is the chemistry subject's oracle, and nothing here reaches for it.

## The capacity is the vector magnitude

An atom assembles by one magnitude of its outermost shell: the deficit to a closed shell. A shell closes at two electrons for the first, and at eight for the main-group shells past it: the duet and the octet. Those are the shell closures that the periodic-law measure stage read off the accumulation in `examples/particle_physics/4_measure`.

An atom with `v` electrons in its outermost shell is `v` short of empty one way, and `closed - v` short of full the other. It forms the smaller of the two in bonds, `min(v, closed - v)`. That integer is the capacity.

The rule takes nothing from outside. The capacity comes from `element.electrons`, the same ledger that the atom stage represents, and the closures come from the same shells. What comes out is the simplest hydride of each element, with the capacity as the count of hydrogens. Carbon at four binds four for methane, nitrogen at three for ammonia, oxygen at two for water. The noble gases at zero bind nothing.

The same capacity gives the bond order of the elements that pair off as gases: H2 single, N2 triple, O2 double, F2 and Cl2 single. It is the deficit to the octet, an integer, with no measured length and no chosen tolerance anywhere.

## Where it stops

One magnitude reads the main group, the first eighteen elements, where the outermost shell is s and p. Beyond argon a d electron arrives, and the valence stops as a single number. This reads no further, and says so. The transition metals and their variable valence stay for a later stage or a later hand.

## Building the legal space

`build_legal_molecules.py` walks the assembly the other way. It enumerates the compositions of carbon, hydrogen, nitrogen and oxygen within a bound. It turns each into the degree list of its atoms, and keeps the ones that a molecule graph can hold. Each atom's degree is its capacity, read from the ledger through the assembly stage. The build takes its valences from the shells, and puts none in by hand. Over carbon zero to twenty, hydrogen to forty-four, nitrogen to six and oxygen to eight, 17499 compositions carry a legal valence structure.

The keep decision is `connected_multigraph` in [`src/python/engine/analysis/measure/graph_realizable.py`](https://github.com/dstroy0/orior/blob/c5f39d1f495146ba09c19b0707bbb272e6ab0513/src/python/engine/analysis/measure/graph_realizable.py). It is a domain-blind test of whether a connected multigraph exists for a given list of degrees. It is the same gate that the wide-set detector runs: the build of the legal and the detection of the legal are one test. It is a necessary condition, and not a sufficient one. The built space is far larger than the molecules that exist. CO2 is in it, and so are CO4 through CO8, which are not molecules.

The build carries the verification itself, as the crystallography oracle checks a deposit. It never read which molecules exist, and it agrees with the real set on a truth that it did not use. Of the 3982 real neutral C/H/N/O molecules inside the bound, the build makes 3979. The gate names the three misses: two net-neutral salts, and carbon monoxide, whose triple bond and lone pair one fixed valence cannot hold.

The built space is the outer bound that the valence rules draw, and reality is a subset of it. This set of real molecules confirms 3979 of the 17499 built.

## Legal against a wide set

`legal_against_a_wide_set.py` asks whether a molecular formula can carry a valence structure at all. Read the valence of each atom, the bonds it makes. Three integer conditions then decide it:
- the sum of the valences is even, because a bond spends two, one at each end;
- no atom carries more valence than all the others together;
- the sum is at least twice the atom count less one; else too few bonds join the atoms into one piece.

Each is an equality or a comparison on integers, with no tolerance.

The conditions are necessary, and not sufficient. This is a sift, and its measurement is as one, against a wide set. The set is the molecular formulae of the first ten thousand PubChem compounds, which `utils/maint/data/fetch/fetch_pubchem_formulae.py` fetches. It is a range of identifiers, and not a curated pick. Of 10050 formulae, 530 are ions, and 292 carry an element that the table does not. The run sets both aside, and counts them.

Of the 9228 that are neutral and covered, 9183 pass, 99.5 percent. 45 error: 44 for too few bonds, and one for an over-connected atom. On inspection, the 44 are net-neutral salts. Each is an organic cation and a separate counter-ion written as one formula. That is not one covalent molecule, and it is right to error.

The crafted illegal formulae are the negative control. CH5 errors for an odd valence sum, CH2 for an over-connected carbon, and a lone C for a single atom, each for its own reason.

This detects the formula that could be a molecule. It does not check a particular structure. Take whether a given arrangement satisfies the octet at each atom at once, with degree equal to capacity everywhere. That is a whole-molecule proposition, and it is the chemistry subject's sift instead of this one.

## The boundary with chemistry

This reads the integer count off the atomic structure, the atom subject's to give. How long a bond is, what angle two of them make, and how much energy one holds come from measurement. They are the chemistry subject's oracle. The chemistry subject also carries the octet as a whole-molecule sift: degree equal to capacity at each atom at once, against a permutation null. This subject stops at the per-atom count and the formula-level existence above. The two do not overlap: one counts the bonds the shells force, the other measures the bonds that form.

The two meet at one integer as a cross-check. The capacity here, `min(valence, closure - valence)`, equals the degree that closes the chemistry subject's octet at a main-group atom. It is the same number, reached by two routes across two subjects. A disagreement on a main-group atom would mean one of the two is wrong.

## Running it

```
python examples/molecules/1_represent/assembly_from_atomic_properties.py
python examples/molecules/1_represent/build_legal_molecules.py
python utils/maint/data/fetch/fetch_pubchem_formulae.py
python examples/molecules/6_oracle/legal_against_a_wide_set.py
```

The element ledger generates the assembly stage, with no corpus and no fetch, and its output does not drift between runs. The detector reads a wide set that the fetcher gathers from PubChem once, in polite chunks, cached under `build/pubchem`. Without it, the detector still runs its controls.

**Author:** dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
