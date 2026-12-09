# The CASMI workbook

**Purpose:** One place where every idea the CASMI program rests on is written beside what is behind it. A reader then knows at a glance which claims are proved, which are measured, which are built but unmeasured, and which are still only theory.
**Scope:** `workbooks/casmi/`. The program is `examples/chemistry/casmi/`, and the machine it runs on is the engine workbook, `workbooks/engine/`.

## How an entry is retained

Every claim carries one status, and the status says what backs it:

| status | what it means |
|---|---|
| **proved** | an exact check ran over the whole set and found no exception; the count is given |
| **measured** | a number was taken on named files; the number is given, and whether it survived |
| **built** | the code exists and runs; no measurement yet says whether it helps |
| **theory** | stated, not built |
| **refuted** | measured, and the measurement went against it; retained, with the number, and not tried again blind |
| **not so** | fails on its own arithmetic or in any machine, before anything is measured; retained, with the reason |
| **not taken** | a technique weighed and set aside, with the reason it is not used here |

A claim changes status only when a run changes it, and the run is named. Nothing is deleted. An idea that failed stays, with the number that failed it.

## Entries

| file | what it holds |
|---|---|
| [casmi_problem_table.md](casmi_problem_table.md) | the CASMI problem part by part: the chemistry and scoring, what the program does for each part, what it wants, every hypothesis tried with its result, the ranking's algebra, and what the program asks of the engine |

## The files it runs on

| file | what it is |
|---|---|
| `train.parquet` | 2,539,608 reference spectra in 21 row groups, ZSTD with dictionary encoding; the known structures, used whole as the validate set |
| `test.parquet` | 1,213 query spectra of 400 molecules in 1 row group, Snappy; rows of the train file, which Kaggle replaces with the hidden test as it runs the notebook |
| `train_slice.parquet` | a slice of the train file, a fast validate for a change before the full run |

## The ledger

Every measurement of the ranker and the ingest, in the order it was taken, with its files and its result. A validate run ranks the train file's molecules against the train file; a test run ranks the test file's molecules against the train file and writes the submission.

| run | on | result |
|---|---|---|
| slice validate, parquet-direct ranker | `train_slice.parquet` | MRR@25 778,263 ppm; places 173 30 10 5 6 2 0 1 0 1 1 1 … with 19 not listed; 14.4 s wall, device peak 1.07 GB |
| full validate, parquet-direct ranker | `train.parquet` | MRR@25 883,984 ppm; places 205 22 9 1 4 2 0 1 0 2 1 0 0 1 1 0 1 … with 0 not listed; 2 min 42 s wall (was about 40 min); read 100 s, match 19,429,790,476 lanes in 44 s; device peak 2.0 GB |
| test, parquet-direct ranker | `test.parquet` against `train.parquet` | submission byte-identical to the earlier one; 400 molecules, 0 given C; match 62,772,230,394 lanes in 131 s; device peak 5.26 GB, over the 2.31 GB declared |
| test, sweeps in pieces (whole-upload cause found) | `test.parquet` | submission identical; device peak 2.315 GB, still 8 MiB over the declaration; the norm sums' first pass uploaded each member's records whole |
| test, group sums padded with one shared zero | `test.parquet` | submission identical; device peak 1.90 GB, under the declaration, but the shared zero made each piece one lane and each lane upload over 1 GB; the norm sums took 92 min; **refuted**, replaced |
| test, group sums as three planes with no index | `test.parquet` | submission identical; device peak 1.89 GB; 4 min 29 s wall |
| slice validate, after the sweep fix | `train_slice.parquet` | MRR@25 778,263 ppm, places unchanged; device peak 1.07 GB |
| ingest, on the device | `test.parquet` | 13 of 13 members sealed and rebuilt lane for lane, 0 checks failed; 3,253,454 lanes, crystals 6.5 MB; device peak 252 MB, 2.8 s; set root `6f160318…` |
| validate misses, each written with its cause | `train.parquet` | MRR@25 883,984 ppm and the places unchanged; of the 45 misses, 2 a candidate with no matched peak and 43 outranked, 34 of them by a structure of the answer's formula; 19 of the 43 lose by less than 1% of the first's cosine squared and 8 by less than 0.1%; 22 sit at place 2 |
| train file against the competition zip | `train.parquet` | CRC-32 `0x30521eba` against the zip's `0xd097ecdb`: bytes 2,105,115,203 and 2,105,131,715 each lost bit 2, and the intensity leaf of row group 8 did not decode; the file restored from the zip reads `0xd097ecdb`, and each run script checks it first |
| full validate, cells by the tier hierarchy | `train.parquet` | MRR@25 883,984 ppm; places 205 22 9 1 4 2 0 1 0 2 1 0 0 1 1 0 1 … with 0 not listed; match 19,429,790,476 lanes in 54 s; 291,281 pairs, 4,667,832 groups, 4,682,694 matched lanes retained; device pool 1.5 GiB, 256 MiB declared past it; tessera peak 6.32 GB with the stacks of the device threads |
| test, cells by the tier hierarchy | `test.parquet` against `train.parquet` | 400 molecules, 0 given C; match 62,772,230,394 lanes in 166 s; 528,123 pairs, 8,816,975 groups, 8,859,804 matched lanes retained; 300 s to the last list; submission at `build/results/submission.csv` |
| Python form, validate | `train.parquet` | MRR@25 883,984 ppm; places 205 22 9 1 4 2 0 1 0 2 1 0 0 1 1 0 1 … with 0 not listed; 4,653 inside, 291,281 pairs, 4,667,832 groups, 4,682,694 matched lanes retained, each the driver's; 42 s on the host |
| Python form, test | `test.parquet` against `train.parquet` | submission byte-identical to the driver's, sha256 `5195b40a…`; 6,452 inside, 528,123 pairs, 8,816,975 groups, 8,859,804 matched lanes retained, each the driver's; 82 s, peak resident 19.4 GiB; the notebook's cells give the same bytes |
| Kaggle submission, the Python form | the hidden test against `train.parquet` | public MRR@25 0.136; on `test.parquet` the notebook gave the local run's counts, 104 s |
| validate, lists composed with COCONUT | `train.parquet` and COCONUT's December 2026 CSV | the answer's place by InChIKey14 on four lists, as the run stands, then with the answer's train entries struck (MRR@25): train only 0.8840, 0; train then COCONUT 0.8835, 0.0855; train and COCONUT in turn 0.8635, 0.1642; COCONUT then train 0.2856, 0.2856. Not taken: the driver does not take candidates from a database |
| unseen | `train.parquet`, each answer's structure out of the references | 55,599 reference spectra out and 2,482,825 kept; all 250 answers with no reference spectrum; MRR@25 0 |
| overlap | `train.parquet`, each answer's structure out of the references | 396,366,458 lit reference peaks through the bound program against 303,775 bins a kind; the word reader equal to the exact reader on 4,194,533 lanes; best spectrum by h² / r holds a median 361 per mille of the query's peaks; the answer less the neighbor +CH2 on 68 queries, +O on 51, 0 on 49, +H2 on 46, −O on 44 of 1,178; 986 s of the stage. A8 on the best spectrum: the answer first on 29 and in the first 25 on 124, MRR@25 0.0432, 20 s; on the eight best structures, first on 56 and in the first 25 on 291, MRR@25 0.0918, 146 s; 5 checks, 0 failed |
| ingest, on the device | `train.parquet` | 379 of 379 members sealed and rebuilt lane for lane, 0 checks failed; 3,441,431,285 lanes, crystals 7.06 GB of 6.88 GB raw (102.5%); device peak 2.07 GB against 1.31 GB declared, 52 min; set root `2e3a6918…` |

## The hypotheses

Every design decision weighed, with what decided it.

| # | the idea | what decided it | status |
|---|---|---|---|
| **H1. Read the file directly** | The ranker reads the three double columns and seven text columns straight from the parquet file through the engine's decoders, and computes on the stored bits. | The full validate fell from about 40 min to 2 min 42 s, with the MRR@25 and every place unchanged. | **measured** |
| **H2. Compute on the stored bits** | Every double is its 64 stored bits, read as m · 2^(E − 1075), and every program works on m and E with exact wide-integer arithmetic. | The ion sums match the engine's own C sum on every formula (0 differ); the device matches the host on every lane of every stage checked. | **measured** |
| **H3. No crystals for ranking** | The ranker needs no crystal of its own: it reads the file and processes the stored bits without unzipping into forms. | The parquet-direct ranker ranks the whole train file in 2 min 42 s with no crystal built. | **not taken** (crystals are not read for ranking) |
| **H4. Intensities on the row's least power of two** | Each intensity is retained as m · 2^s, s its exponent above the row's least nonzero exponent; the row's common power of two cancels in the cosine. | The cosine score is a ratio M²/(QR) in which the row's power of two divides out of both sides. The score run matches the host on every lane. | **measured** |
| **H5. The match retained on the device** | The match builds its index, runs its program, counts and sorts its retained lanes and gathers them on the device, and copies back only the retained lanes. | On `test.parquet` 62.8 billion lanes reduce to 8,859,804 retained lanes on the device; only those cross back to the host. | **measured** |
| **H6. Sweeps in pieces within a byte budget** | Each sweep runs its lanes in pieces of at max 1 GiB, uploads only the records its lanes read, shares one copy among members passed the same records, and positions the group sums as three planes read with no index. | Device peak fell from 5.26 GB to 1.89 GB on the test run, under the declaration, with the submission byte-identical. | **measured** |
| **H7. Ingest the whole file** | `--ingest` seals every member of the parquet file (the footer and each leaf of each row group) as a crystal of a set through the engine's ingest, nothing dropped and nothing reshaped. | The engine's parquet source seals each member as the stored bytes and rebuilds it lane for lane. On the device: `test.parquet` 13 of 13 and `train.parquet` 379 of 379 members sealed and rebuilt lane for lane, 0 checks failed. | **measured** |
| **H8. Pick columns into forms before the math** | Read a chosen subset of columns into layouts of the ranker's own and seal those. | This reshapes the data the program is required not to reshape: it drops columns and organizes the file into forms before the math. | **not taken** |
| **H9. The misses are isomers** | The answers the ranker misses lose to a structure of their own formula, whose spectrum the cosine cannot tell from theirs. | On `train.parquet` validate, 34 of the 45 misses lose to a structure of the same formula; 18 of the 19 that lose by less than 1% of cosine squared do. | **measured** |
| **H10. The score is the cosine** | The score program's M² over Q·R is cos². | The match's inside reads 4 where the peaks match: M² over Q·R is 16 cos² on every pair. Lists and the MRR are unchanged by the constant; the miss lines divide it out. | **not so** (it is 16 cos²) |
| **H11. The pieces pick the formula** | Among a query's formulas that survive the sift, the answer's formula covers the most of the query's intensity with its pieces. | The test: the answer's place among the sifted formulas of each of the 1,184 validate queries, by intensity covered. The null: a random place among them, by the same count. Dashed where the answer's mean reciprocal place is not above the null's. On `train.parquet`, `casmi_driver --rank … sift`, all 1,184 queries, ties counted against the answer: the mean reciprocal place is 0.0444 and the null's 0.0479. The answer is first on 12 queries and inside the first 25 on 205, at a median place of 151. The 582,930 formulas explain 119,072,909 peaks, a mean of 204 a formula: a sub-formula of a large ion fits almost any peak. | **dashed** |
| **H12. A fragment score ranks isomers** | A structure's bonds broken in the order of their dissociation energies give fragments, and the fragments set against the query's pieces rank the answer above the other structures of its formula. | The test: the MRR@25 of the 250 validate molecules over their COCONUT candidates by that score. The null: a random place among the same candidates, 0.124. A second null: each query's peaks swapped for those of another molecule with a precursor near its own, which must drop the answer to the first null. Dashed where it does not beat 0.124, or where the swap does not drop it. On `train.parquet` and COCONUT's December 2026 CSV, `casmi_driver --rank … fragment`: the candidates are the COCONUT structures whose formula's mass is inside one of the molecule's query ranges, one to an InChIKey14. The answer is among them for 249 of the 250 molecules, a median 45 candidates a molecule (90th 162, max 387). A random place gives 0.1237. The driver reads all 18,036 SMILES; 1 graph's formula is not COCONUT's, and 2 hold an element outside the table. The fragments are cuts two steps deep, each cut by the bond energies of the LibreTexts table. A structure takes its best query by explained intensity over lit intensity, then by the least cut energy. Ties count against the answer. On its own queries the MRR@25 is 0.2714, with the answer first for 35 molecules and inside the first 25 for 193. On its partner's queries the MRR@25 is 0.1243, the null's. The validate molecules are natural products and COCONUT is a natural-product database. The answer is then nearly always a candidate. That share is not a measurement of the hidden test. The driver does not take its candidates from a database, and builds the answer from the spectra. The fragment stage over COCONUT is out of the driver. | **not taken** |
| **H13. The rules of chemistry cut no real molecule** | Bredt's rule, ring strain, Hückel's 4n + 2, heteroatom chains and tautomer collapse are safe cuts of the assembly tree. | The test: each rule applied to every structure of the train file and of COCONUT. Dashed for that rule as a cut where one real structure breaks it; the rule then becomes a score. | theory |
| **H14. The formula sift holds on timsTOF** | The answer's formula survives the sift on the hidden test's instrument. | The test: the sift on the validate queries whose instrument is a timsTOF. Dashed where one answer's formula is cut. On `train.parquet`, `casmi_driver --rank … sift`: the device gives each query's window as a range of neutral masses. Each range agrees with the window stage on all 60,104,576 (query, formula) pairs. Over 113 element sets of the train's formulas, the sift keeps the answer's formula on all 1,184 queries, a median 240 formulas a query (90th 1,421, max 2,934). The envelope's edges come from these same spectra. No measurement bounds the hidden test's worst error. | **survived** on validate |

## The rules the program follows

| rule | what it means |
|---|---|
| **The file is the data** | The program reads every value as the stored bits of its double and does not reshape the file before the math. |
| **Exact, nothing chosen** | Every value is an exact integer and every verdict a sign the device returned; no threshold, tolerance or floating-point step enters. |
| **The engine's ingest is the engine's** | The whole-file ingest and its parquet source live in the engine; the program calls them and does not change them. |
| **The device does the sweep** | Every stage over many values is one record-machine sweep, a job on the tessera daemon, built on the host and run on the device. |
