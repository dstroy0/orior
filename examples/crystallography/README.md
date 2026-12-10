# Crystallography

**Purpose:** Run a published cell from deposited text through to a checked answer, and see what each stage decides before the next one reads it.
**Scope:** `examples/crystallography/`

| stage         | script                                  | what it answers                                             |
| ------------- | --------------------------------------- | ----------------------------------------------------------- |
| `1_represent` | `a_cell_as_exact_points.py`             | what the reader keeps and what it threw away                |
| `2_partition` | `what_a_grid_costs.py`                  | what the voxel cost and what the scale recovered            |
| `3_reference` | `what_a_grid_invents.py`                | how much of a reading a shuffle also reaches                |
| `4_measure`   | `period_from_the_difference_set.py`     | what the instrument returns, with no answer key             |
| `4_measure`   | `doping_from_shared_sites.py`           | which sites hold two elements, read by incidence alone      |
| `4_measure`   | `doping_after_symmetry_expansion.py`    | the same count over the whole cell, by mineral family       |
| `5_sift`      | `lattice_breaks_the_product_rule.py`    | how far the histogram bound is out on a lattice             |
| `6_oracle`    | `proof_positive_control.py`             | whether it matches what somebody else published             |
| `6_oracle`    | `doping_against_deposited_occupancy.py` | whether the doping found agrees with a column it never read |

The subject had the name `crystals`, and was one stage deep, with only the oracle. The record gave a reason for the absence of the other five. A CIF parse and the tile of a right angled cell are domain knowledge, and not a demonstration. They belonged in the engine.

That was right about where the reader belongs, and wrong that there was nothing to show. The reader decided the result. It put each site on a grid of 0.25 angstroms on the way in. Each crystal number in the ledger then carried that grid instead of the deposit.

## Why this subject is where that shows

The Crystallography Open Database publishes the cell edge for every entry. The periodicity is a number somebody else measured, refereed and wrote down before this instrument existed. It is the only positive control in this work with an answer nobody here produced.

Each control in the tree until the protein structures was a memoryless process. One of those shows only that an instrument does not invent structure. It cannot show that an instrument finds structure that is present. This work reported a protein as unstructured twice before it saw that difference.

The same property makes a reader's own error visible here and nowhere else. Everywhere else the rounding happens against nothing to check it with.

## What the stages found

**453 of 453 axes over 151 structures now equal the published edge exactly.** Not inside a tolerance. Equal, as integers.

The previous reading of the same corpus recovered 453 of 453 axes _inside one voxel_ at a mean absolute error of 0.0124 angstroms and a worst of 0.0554. None of that error was in the deposit or in the detector. Stage two isolates it: over 111 axes the grid reading lands inside one voxel every time and lands **on** the published edge zero times.

Stage two also sweeps the scale of the exact reading. Each scale from 16 digits to 4096 returns the same 111 of 111 axes. This path multiplies a coordinate by an edge once, and the decimal places of the two operands simply add. At 8 digits one entry will not fit, and at 4 digits twenty seven will not. Those raise instead of a round, and so the loss is never quiet.

The digits that a path needs are a property of its arithmetic, and not of its source. One multiplication is the cheapest case there is.

Stage three gives the background. Scattered points and shuffled elements both return exactly zero against a live count of 6. The whole of an exact lattice reading is therefore the lattice. The grid returns 0.79 live, 0.003 scattered and 0.39 with the elements shuffled.

A cell holds two or three elements. A permutation of them agrees at about one in k by count alone. Thus about half of what the grid reported is a number that a shuffle also reaches. Nobody subtracted that floor from any grid result here.

Stage four shows what the measure considers. There is no sweep and no ceiling. Each difference between two occupied coordinates is a candidate, and that set is complete. A period that agrees with anything is, by construction, a difference between two things that agree. Over 24 axes the winner beat every candidate that was not a multiple of it, and on 23 of them nothing else agreed at all.

Stage five is the reading that the old README said nobody did. The anchor cascade over a published cell survives at **3.85 times** the product of its anchors' rates, up to 30 times on one entry. The product rule assumes independent anchor positions, and a lattice is the arrangement where they are least so. It stays a necessary condition either way, since each place with the pattern still survives.

**That figure comes from twelve structures, and it does not survive the whole cache.** Over 3639 structures it is 0.97, and the section below says why the two numbers are both correct and why neither should stand alone.

The crystal case is also the only one where the cascade needs no tolerance. A protein is a cloud of real valued coordinates. Two occurrences of one motif never land on identical offsets. `examples/proteins/5_sift` extends a tolerance of one voxel in each direction to get any match at all. Here a displacement either lands on an occupied place or does not.

## Doping is in the motif, and the period never sees it

A substitutional dopant is two elements written at one crystallographic position. That is a
statement about incidence. The instrument that reads it is the same one that reads all else
here. `representation.exact.contested` returns the positions with more than one value, and it is
domain blind. In a text that is one index with two symbols. In a structure it is a doped
site.

The search reads nothing about the cell. No edge, no angle, no tile, no conversion to angstroms.
Two sites share a position when the deposit wrote the same three fractional coordinates twice.
Equality on exact integers decides that.

### Every figure below is measured at one moment, and the moment is named

**Corpus of 6727 to 6730 deposits, measured 2026-09-16 16:07 UTC.** The range is not sloppiness: the
fetch was still running and three entries arrived during the fourteen seconds the two measures took.
Each number in this section comes from that one snapshot. A comparison between them is valid.
None of them is final, and the growth series below says why that matters.

|                                                                          |                      |
| ------------------------------------------------------------------------ | -------------------- |
| entries read                                                             | 6659                 |
| entries with no atom site loop                                           | 68                   |
| entries carrying at least one shared position                            | 2019, which is 30.3% |
| shared positions found by incidence                                      | 6662                 |
| of those, sum to a full site, pure substitution                          | 5479                 |
| sum to less than a full site, substitution over a partly vacant position | 1117                 |
| sum to **more** than a full site, more atoms than the position holds     | **66**               |
| physically consistent                                                    | 6596 of 6662, 99.0%  |
| every element published at full occupancy                                | 9                    |
| single-element positions under full occupancy, declined as vacancies     | 10460                |

The detector and the oracle report 6655 and 6662 shared positions from the same corpus, and the
difference is the detector's early return. It treats an entry whose coordinates all fail to parse as
unreadable, and the oracle does not.

### The growth series

The same measurement over a corpus as it grew:

| corpus | shared positions | physically consistent          |
| ------ | ---------------- | ------------------------------ |
| 758    | 126              | 126, all                       |
| 999    | 408              | 408, all                       |
| 1200   | 712              | 712, all                       |
| 3744   | 4352             | 4301, with 51 over a full site |
| 6730   | 6662             | 6596, with 66 over a full site |
| 7414   | 7208             | 7136, with 72 over a full site |
| 8799   | 8152             | 8079, with 73 over a full site |

The last row is the first measurement against a cache that no longer grew. Each figure above it
came while the fetch still ran, and each carries its moment. It is also the row that says what the
inconsistent positions are. 1426 more entries produced ONE more position over a full site, 72 to 73.
The count does not track the corpus.

These are a fixed set of old depositions, and not a rate of wrong deposits. The earlier rows climbed
because the corpus had not yet reached the end of them.

A detector holds across 1200 deposits, and then meets 66 deposit defects at 6730. That is an
instrument against a real corpus. Perfect consistency holds to 1200 entries, and stops before 3744.

### What the inconsistent positions are

A shared position where the deposit gives each element full occupancy contradicts either this
reading or the deposit. Each one inspected so far was the deposit. COD 1011256, from 1933, writes

    Si1 Si4+ 8 d 0.25 0.25 0.875 1.
    Al1 Al3+ 8 d 0.25 0.25 0.875 1.

Identical coordinates, identical Wyckoff character, both at full occupancy: sixteen atoms on eight
places. It is how an older deposit describes a disordered site: it names both partners with no
normalization. The coordinates matching character for character is what rules out the reading and
leaves the deposit.

**This page once called that count the one that would falsify the reading, and that was a badly
built test.** A number whose appearance should settle a question cannot settle it when both answers
produce the same number. Name a falsifier, but not what separates it from the alternative, and the
test looks decisive and is not. A read of the deposit separates them. It shows that 1.0% of shared
positions in this corpus are deposits that disagree with themselves.

The converse is the half that is easy to lose. 10460 positions carry a single element under full
occupancy. Those are vacancies. Nothing substitutes there, and the atom is simply absent some of
the time. A detector that called each occupancy under 1 a dopant would fail on all
10460, and they outnumber the shared positions by more than three to two.

Nobody told the measure what the substitutions are. Fold charge and case together. The corpus
then leads with Al/Si at 1838, then Ca/Na at 403, Fe/Mg at 368, Al/Fe/Mg at 184 and Al/Fe/Mg/Ti
at 146. Al/Si with Ca/Na is the plagioclase coupled substitution. Thus the usual substitution in the crust
came out on top of a reading that knows no chemistry and never looked at a cell.

Doping does not disturb the recovered period. The
cell repeats whatever it contains, dopant included. The lattice does not change. An ideal doped
crystal is still exactly periodic, and stage four's two measures read two different things out of
one set of points.

### How complex the doping gets

Two elements on one position is the common case. Read one cell
each across the corpus. 705 positions hold two elements and 34 hold three. The tail runs to
**one position with ten**: `Ce/Dy/Er/Gd/La/Nd/Pr/Sm/Y/Yb`, a rare earth site that took whichever
lanthanides were in the melt. Three separate spinels hold seven at once, `Al/Cr/Fe/Mg/Ni/Ti/V`.

Count the distinct substitution types per deposit: 135 entries carry one, and
**83 carry two at once**. Two at once is a coupled substitution. A lattice swaps ions of unequal
charge that way and stays balanced. The plagioclase series runs Al for Si on one site against Ca for
Na on another, and neither half works alone. Nobody told the measure that, and it has no charges in it.

### Symmetry expansion counts more places and finds no more doping

A CIF publishes the asymmetric unit and the operations that generate the rest of the cell.
`doping_after_symmetry_expansion.py` applies them and counts again.

At the same snapshot, 6668 readable entries, the shared positions go from 6667 to 50188, **7.53 times
as many**. Nearly all of that rise is arithmetic: a symmetry copy of a site that the asymmetric
reading already found. Nearly all. **Three entries hold a shared position that exists only after
expansion**, and they are worth more than the ratio is. Two are below. The third appeared with
the corpus past 3744, and nobody inspected it yet.

6612 of those entries publish symmetry operations. None errored for a denominator that does not
divide 24, and the placement bound deferred none.

`1001125` puts Ta at (1/2, 1/2, 0.238) and W at (1/2, 1/2, -0.238). An operation that takes z to -z
carries one onto the other. Tantalum and tungsten substitute readily. This is an ordinary solid
solution that the asymmetric unit does not show.

`1509166` puts O at (0, 1/2, 0) at full occupancy and Ag at (1/2, 0, 1/2) at half, in `I 4/m m m`.
The I centering carries the first exactly onto the second. An anion and a cation share one orbit,
with a sum of one and a half atoms on a site that holds one. That is a defect in a published deposit,
and nothing short of expansion surfaces it.

So expansion is a detection. A poor detector by rate, and the right tool for what it finds.

### The count is 3 as of a moment, and the moment is the point

**3 of 6668 entries, measured 2026-09-16 16:07 UTC, while the corpus still grew.** Not 3 as a
settled fact. The same measurement gave four values:

| corpus       | count | why it was that                                    |
| ------------ | ----- | -------------------------------------------------- |
| 1228 entries | 0     | the real cases were not in the corpus yet          |
| 2801 entries | 5     | three of the five were a parser artifact           |
| 2853 entries | 2     | artifact removed, two real cases remain            |
| 6668 entries | 3     | a third arrived with the corpus, not yet inspected |

Each was correct for its corpus and its parser. A reader learns more from the sequence than from the
final value. The sequence says what the measurement is sensitive to. Corpus size found the real
cases, and a parser defect invented three others.

The artifact is worth a name. Deposits mark an undetermined position with the sentinel `-1` and the
flag `dum`. That reduces into the cell at the origin, and collides with any real atom there.

Dickinson's 1920 wulfenite (`1011170`) writes its unsolved oxygen that way, and the reading
reported that Mo and O share a site. A cation and an anion cannot occupy one place. That
impossibility is the only thing that announced it. No consistency check and no schema would.
`crystal.site_table` drops `dum` rows now.

The drop changed what each exact reading in this subject ingests. A second read of both published
figures took `dum` kept and dropped, over all six entries that carry one. No recovered period moved,
and no agreement with a published edge flipped: **453 of 453 and 1455 of 1455 both are.**

The tile puts a spurious atom at the origin into each copy of the cell. It shifts each plane the
same way, and the lags that agree do not change. A period is a statement about repetition, and a
defect that repeats perfectly does not disturb it. A count, a density or any distance would
move.

The expansion is exact, and that took a second scale. A translation of 1/3 is not a decimal at any
number of places, because 10^n factors into twos and fives and three divides neither. An R-centered
operation is full of thirds and the corpus is full of R-3. Carry those through the decimal scale, and each copy they generate moves. A symmetry copy would
land beside the atom that it should land on, and the doping at that place would vanish silently.

Thus coordinates in `representation/structure/symmetry.py` are integers in units of
1/(24 · 10^1024). An operation whose denominator does not divide 24 raises instead of a round. Across
the corpus nothing raised: 24 satisfied each operation that the deposits published, eighths included.

### What that cost to learn

The first version of the doping measure went through `crystal.exact_points`, and inherited a
dependency that it had no use for. `exact_points` errors on any cell that is not right angled, and the
minerals that carry doping are overwhelmingly monoclinic and triclinic. 498 of 697 entries came
back unreadable. The measure looked like a failure on three quarters of the corpus. In fact it got
three quarters less corpus. The fix was the smallest reading that answers the question, and the
same run then read each entry.

### Stages four and six took the lesson, and stage five did not

Stages four and six read `crystal.exact_sites`, which works in fractional space and consults no cell
and no angle. Stage five still reads `crystal.exact_points`, at
`examples/crystallography/5_sift/lattice_breaks_the_product_rule.py:142`. It still pays the cost
the section above describes. An errored entry returns `(None, None)`, and the loop does `continue`. The
closing line then reports a median over what survived, and nothing on the page names the
denominator.

`utils/maint/analysis/survey/crystal_gate_census.py` counts what that costs. **Measured over `build/cod`
2026-09-16 after the fetch finished, 8885 entries:**

| verdict                               | entries | share |
| ------------------------------------- | ------- | ----- |
| admitted to the exact reading         | 4470    | 50.3% |
| errored, cell not right angled        | 4411    | 49.6% |
| errored, no cell published            | 4       | 0.0%  |
| errored, no atom sites                | 0       | 0.0%  |
| errored, coordinate not plain decimal | 0       | 0.0%  |

The same census at 7459 entries, while the fetch still ran, gave 3708 admitted against 3747 errored.
That is 49.7% against 50.2%. The gate's tax is a property of the gate and of what the
fetch searches for, and it does not move as the corpus grows.

Half is the least useful number here. The error is not even over the corpus. A right angle is a
property of the crystal system. The crystal system is not independent of the mineral family that the
fetch searched under:

| family     | entries | admitted | share |
| ---------- | ------- | -------- | ----- |
| garnet     | 408     | 398      | 97.5% |
| spinel     | 738     | 715      | 96.9% |
| melilite   | 131     | 125      | 95.4% |
| olivine    | 450     | 429      | 95.3% |
| perovskite | 167     | 152      | 91.0% |
| carbonate  | 403     | 122      | 30.3% |
| tourmaline | 283     | 13       | 4.6%  |
| amphibole  | 363     | 13       | 3.6%  |
| feldspar   | 275     | 8        | 2.9%  |
| apatite    | 303     | 7        | 2.3%  |

A stage five figure over this cache is a figure about its cubic and orthorhombic half. Feldspar
gives 8 entries out of 275 and amphibole 13 out of 363, and neither absence appears anywhere in the
output. A check that cannot fail closed has to have a failure that looks different from its answer.
Zero findings over a root that vanished counts as a defect. The census exists to put the
denominator beside the result.

The two censuses together show that the error is structural. Amphibole grew
from 307 entries to 363, and its admitted count stayed at 13. The gate admitted none of the 56 that
arrived.

Apatite grew from 286 to 303 and stayed at 7. Mica grew from 361 to 365 and stayed at 52.
A family's crystal system is a fact about the mineral. A bigger sample of it does not arrive any
more right angled than the sample already contained.

Carbonate is the exception, and its admitted share shows what the family column means. Carbonate
went from 154 entries at 5.2% admitted to 403 at 30.3%. The gate admitted 114 of the 249 that
arrived, against 8 of the original 154.

`utils/maint/data/fetch/fetch_cod_doped.py` states in its header that the family is provenance. It
records the search term that returned the entry. The family carries no mineral classification.
Rhombohedral calcite and orthorhombic aragonite are both carbonates, and only one of them has right
angles. When the admitted share of a family moves that far between two samples, its label holds more
than one crystal system. The header's
warning arrives here as a number.

Whether to lift the gate is a separate question. This section measures what the gate errors.

### The product rule fails in both directions, and the default limit only ever showed one

`examples/crystallography/5_sift/lattice_breaks_the_product_rule.py` stops at 12 structures unless
the caller passes a count. **Over the whole cache on 2026-09-16, it reads 3639 structures and draws
145560 needles, and its closing median is 0.97.** At 12 structures that median is 4.33 and at 40 it is 4.53.

**The measurement of this stage is at the 7459 entry moment, and the two above it are at 8885.**
The cache finished after this run. Stage five did not run again on the larger one, because the
repeat costs hours and a partial repeat would mislead.

The walk goes through the cache in filename order. A run stopped early sees the low identifiers,
and almost none of the single-element structures. That is the same bias as below, by a different
route. A complete measurement at a named moment is worth more than an incomplete one at a later
moment.

3639 is the second denominator this stage drops quietly. The census above admits 3708 entries to the
exact reading, and the run reports 3639. A structure that gives no needle hits
`if not ratios: continue`, and leaves no trace in the output. The 69 entries between the two numbers
are not failures of the cascade, and not successes either. The cascade never asked them a question.

The median did not drift. It reports a mixture of two populations that fail the product rule in
opposite directions, and `utils/maint/analysis/survey/sift_ratio_by_elements.py` separates them:

| population            | structures | median of per-structure medians | share above 1 |
| --------------------- | ---------- | ------------------------------- | ------------- |
| one element           | 1959       | 0.32                            | **0.0%**      |
| more than one element | 1680       | 5.91                            | **95.4%**     |
| every structure       | 3639       | 0.98                            | 44.0%         |

The separation is total. Not one of the 1959 single-element structures has a median above 1, and
95.4% of the multi-element ones do. By element count:

| elements | structures | median of medians |
| -------- | ---------- | ----------------- |
| 1        | 1959       | 0.32              |
| 2        | 127        | 3.84              |
| 3        | 445        | 6.13              |
| 4        | 505        | 6.08              |
| 5        | 327        | 7.77              |
| 6        | 135        | 7.67              |
| 9        | 24         | 9.25              |
| 10       | 23         | 9.55              |

The header of that tool states the mechanism: two different faults under one number. An anchor
is `element E at displacement d`, and the rule credits it with the rate at which E occurs.

In a structure with one element, each anchor matches by composition at each occupied place. Each
rate is 1, and the rule predicts that nothing filters. What filters an alignment there is whether the
displacement lands on an occupied place at all. That is geometry, and the rule does not model it. It
over predicts, and the ratio falls under 1.

In a structure with several elements the rates are truly below 1, and the other assumption of the
rule fails instead. It takes the anchor positions to be independent, and a lattice is where they are
least so. It under predicts, and the ratio rises well above 1.

**The 3.85 in the section above is a true measurement of the multi-element population, quoted as
though it were the corpus.** It is the same fault that the doping growth series records one section
earlier, found a second time in a different stage. The default limit of 12 hid it.

The walk goes through the cache in filename order, and a COD identifier sorts as text. The order is
an accident of how the archive numbers its entries, and it is not random with respect to
composition. 1920 of the 1959 single-element structures carry an identifier at or above 9000000. The
first single-element structure of the run is its **345th** row.

**Any limit under 345 sees none of them.** Thus each figure that this stage published came from a
pure multi-element sample, and nothing said so. 12 was not an unlucky draw. No reachable small limit would be a lucky
one.

A closing median over the mixture describes neither population, and moves with what the fetch last
gathered. The two rows are the result. The combined row is an artifact of the composition of this
cache. Do not quote it at all.

## The first attempt at this was built wrong twice

The first exact reading was a separate file under `data/`. It implemented again the CIF parse and the tile that `representation/structure/crystal.py` already did. That is a second copy of the reader. A second copy is one edit away from a disagreement with the first about what a deposit says.

It was then a scratch script instead of an engine change. That fixed one measurement, and left each other domain to read through the bound that caused it. The bound sat in the base primitive, and so it was the bound of each domain.

Both are now correct. `representation/exact.py` is the ingestion primitive, domain blind, and `crystal.py` is a front end over it that knows what a CIF is.

## Running one

```
python examples/crystallography/6_oracle/proof_positive_control.py
python examples/crystallography/4_measure/period_from_the_difference_set.py 25
```

The oracle fills `build/cod` from the archive and everything else reads that cache. The archive is a public service run by people; a second run costs it nothing and the pause between requests is not negotiable.

Stage three is the slow one. Its grid arm compares a full 320 cubed volume at every lag, three times per entry. The exact arm does not have that cost.

**Author:** dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
