# analysis

**Purpose:** Say what belongs in this directory and what does not, and leave a new script one obvious place.
**Scope:** `utils/maint/analysis/survey/`, `utils/maint/analysis/sound/`, `utils/maint/analysis/sift/`.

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

## sift

`sift_counts.c` counts the pairs of bytes of texts, and gives the distance of two bodies and the surprise of a line. It reads its requests on the input and writes its answers on the output.

A Python script imports `orior.py` or `english_sift.py` from this folder. The first call builds the program and starts it, and the program ends with the script. The methods are in `includes/compute/instrument/byte_pairs/byte_pairs.h` and `includes/compute/instrument/english_sift/english_sift.h`.

## sound

`binary_sound.c` writes the binary sound representation of every recording in `build/audio`, one row per 10 ms frame. The method is in `includes/compute/instrument/sound_code/sound_code.h`. It reads WAV, MP3 and Ogg Vorbis files.

It reads any recording and knows no language. To withhold a generic tool protects nothing, because whoever has audio can write one. The corpus does not ship, and that prevents casual misuse: it leaves the hard part hard.

**Author:** dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
