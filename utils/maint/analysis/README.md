# analysis

**Purpose:** Say what belongs in this directory and what does not, and leave a new script one obvious place.
**Scope:** `utils/maint/analysis/survey/`, `utils/maint/analysis/sound/`.

**Everything here reads a corpus through the engine and reports a number.** It uses `src/`, it does not extend it, and it writes nothing outside `build/`.

The rule against `examples/`: an example demonstrates the method on one corpus, for a reader. A survey runs the method across everything to answer a question the research papers ask. Both read a corpus through `src/`, and the difference is who the output is for.

## survey

Questions across the whole tree at once, which feed sections of `theory/workbooks/orior`.

|                                   |                                                                                            |
| --------------------------------- | ------------------------------------------------------------------------------------------ |
| `gate_report.c`, `gate_sweep.c`   | every corpus in the tree through the English gate, and what has been located in the poles |
| `paper_slice.py`                  | one paper cut out of an extracted proceedings volume. It can be read whole                 |
| `papers_probe.py`                 | where the same problem has been worked on, language by language                            |
| `read_length_stability.c`         | replacing a statistic that grows with the amount of data read                              |

## sound

`binary_sound.py` writes the binary sound representation of every recording in `build/audio`, one row per 10 ms frame. The method is in [`src/python/includes/formats/representation/sound/perceived_sound.py`](https://github.com/dstroy0/orior/blob/c5f39d1f495146ba09c19b0707bbb272e6ab0513/src/python/includes/formats/representation/sound/perceived_sound.py).

It reads any recording and knows no language. To withhold a generic tool protects nothing, because whoever has audio can write one. The corpus does not ship, and that prevents casual misuse: it leaves the hard part hard.

**Author:** dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
