# CASMI

**Purpose:** The driver for CASMI 2026 on Kaggle. It ranks the train file's structures for each query molecule from its tandem mass spectra. It ranks exactly, on the device, and writes the submission.
**Scope:** `examples/chemistry/casmi/`. The chemistry, the algebra and every measurement are in the workbook, `theory/workbooks/casmi/`.

## The competition

Each query molecule is one or more MS/MS spectra. The answer is up to 25 SMILES, best first. A guess is correct where its InChIKey14, the first block of its InChIKey, is the answer's. The molecule scores 1 / r for its first correct guess at place r, and 0 where none of the 25 is correct. The score is the mean over the molecules (MRR@25).

The competition takes a submission only from a Kaggle notebook, with no internet and at most 9 h of run time. The `test.parquet` given is rows of the train file. Kaggle puts the hidden test in its place as it runs the notebook. The hidden test is about 1,500 spectra of about 400 molecules, all from a Bruker timsTOF. Each molecule is in one of three classes.

| class | the structure | what reaches it |
|---|---|---|
| 1 | has public reference spectra | a match against the train file's spectra |
| 2 | is in PubChem or COCONUT, with no public spectra | a search of those databases |
| 3 | is in neither | a structure built from the spectra |

The driver here is the reference. It runs on the device, as a job on the tessera daemon, and every measurement comes from it. The notebook that Kaggle runs is a Python form of the same algorithm.

## Building

```bash
bash examples/chemistry/casmi/build_driver.sh sm_86
```

The arguments are the architectures; with none, the build reads the device's own. The build writes `casmi_driver` and `tessera_daemon` under the repository's `build/`. It needs the MMgr and embedded_types submodules (`includes/mmgr`, `includes/embedded_types`), nvcc, and on Windows MSVC.

## Running

| command | what it does |
|---|---|
| `casmi_driver --rank TRAIN.parquet CFG validate` | ranks the molecules of the cfg's query library against every other spectrum of the train file, and writes each answer's place, each miss with its cause, and the MRR@25 |
| `casmi_driver --rank TRAIN.parquet CFG sift` | reserves the same queries as validate and runs the window stage. Then it tests the formula sift and the pick: the answer's formula among the formulas whose mass is inside each query's range, and the answer's place among them by the intensity that their pieces explain |
| `casmi_driver --rank TRAIN.parquet CFG test TEST.parquet` | ranks the test file's molecules against every spectrum of the train file and writes the submission |
| `casmi_driver --ingest FILE.parquet SET` | seals every member of the parquet file as a crystal of the set SET |

CFG is `cfg/casmi.cfg`. It holds the envelope of each ionization mode, the query library of validate and the output paths. The query library is `enveda-np-examples`, the library nearest the test. The driver runs from the top of the repository, and the outputs go to `build/results/`: `casmi_validate.txt`, `casmi_test.txt` and `submission.csv`.

The tessera daemon must be running. The driver submits one job to it and declares its device bytes.

## The memory

The driver takes its memory through MMgr, as the tiers of the platform give it. The set that the run reads once is on the persistent tier for the life of the process. A table of a stage is one cell at a count known before it fills, on the temporary tier, and the stage gives it back newest first. A list that grows by the device's verdicts and outlasts its stage is a text on the movable tier. The run reads it through a copy on the temporary tier. Each device cell is on the temporary tier of the device pool, taken once at its bound, and goes back newest first. A reference spectrum whose lanes pass the chunk of the match runs alone, in slices of the query's peaks.

## The algorithm

Every value is the stored bits of its double, m 2^(E - 1075), and every verdict is the sign of an exact integer.

1. **Ion.** For each candidate formula and each query adduct, the ion's exact mass from NIST's isotope table.
2. **Window.** x is the precursor m/z and I the ion. A formula is a candidate where (x |z| - I) / I is inside the mode's envelope.
3. **Match.** Each query peak meets each peak of each candidate's reference spectra of the same mode. They match where (q - r) / r is inside the envelope.
4. **Peak.** Each query peak keeps its heaviest matched product of intensities.
5. **Score.** A pair's cosine squared, (sum of the kept products)^2 over the product of the two spectra's sums of squared intensities.
6. **Structure.** A structure's score is its best pair over the molecule's spectra and its reference spectra.
7. **List.** The scored structures, best first, then the unscored candidates, to 25. The submission gives each as the normalized SMILES of its first reference spectrum.

## The Python form

`python/casmi_rank.py` is the same algorithm in Python, with numpy, pandas and pyarrow. Its stages, its orders and its exact verdicts are the driver's. On `test.parquet` its submission is the driver's, byte for byte, and its validate gives the driver's places.

```bash
python examples/chemistry/casmi/python/casmi_rank.py validate TRAIN.parquet
python examples/chemistry/casmi/python/casmi_rank.py test TRAIN.parquet TEST.parquet SUBMISSION.csv
python examples/chemistry/casmi/python/notebook_built.py build/casmi/casmi_notebook.ipynb
```

The third command builds the Kaggle notebook from `casmi_rank.py`. Its last cell finds the two files under `/kaggle/input` and writes `/kaggle/working/submission.csv`.

## The files

| path | holds |
|---|---|
| `build_driver.sh` | the driver's build |
| `build_check.sh` | the lane check's build |
| `cfg/casmi.cfg` | the envelopes, the query library and the outputs |
| `src/casmi_driver/` | the entry point and its arguments |
| `src/rank/` | the ranking, each stage a record-machine program on the device |
| `src/rank/rank_sift.cu` | the sift and the pick: each measured m/z as a range of neutral masses on the device, the formulas inside it, and their pieces against the peaks; in `overlap`, each query's nearest train spectrum by the peaks that stay and the peaks that move |
| `src/rank/rank_graph.cu` | a train structure's SMILES as a graph, its fragments cut on the device, the site of Δ from the query's peaks, the candidates that the edits make, and the pairs of edits scored on the device |
| `src/rank/rank_mass.h` | the masses of the sift and the graph stage: exact integers of n limbs in two's complement, n from the widths of the bound program's range fields, on the host and on the device |
| `src/parquet/` | the parquet reader, the footer and one column chunk at a time |
| `src/ingest/` | the whole file sealed through the engine's ingest |
| `src/mass/` | the isotope table, the formula and the adduct |
| `src/check/` | the lane check against an exact host read |
| `python/casmi_rank.py` | the Python form of the ranker |
| `python/notebook_built.py` | the Kaggle notebook's build from the Python form |

**Author:** dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
