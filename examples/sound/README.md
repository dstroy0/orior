# Sound

**Purpose:** Record the representation error found here, and the noise filters that read a sound signal as points with values.
**Scope:** `examples/sound/`

| stage                | present                             |
| -------------------- | ----------------------------------- |
| `1_represent`        | `vocalization_scale.py`             |
| `2_partition`        | none                                |
| `3_reference`        | `period_background_and_its_null.py` |
| `4_measure`          | `noise_removed_to_the_bit.py`       |
| `5_sift`, `6_oracle` | none                                |

## The scale error

The first read of the vocalizations was at 8 kHz, with one byte per sample. A whale song unit lasts one to three seconds. At that rate the statistic read inside a single call, and never saw the arrangement of the calls. Animal and human recordings overlapped in the results. A read of one symbol every 10 ms separates them completely.

That mistake cost a published order, and it is why the first script here is a stage one script. The right scale was the entire job. `vocalization_scale.py` reads the same recordings at both scales and shows that the two answer different questions.

## The noise filters

The stage three and stage four scripts are a different line of work on the same subject. That is a noise filter that reads a sound signal as points with values, and rejects a component that it can identify. They rest on one principle. A filter can reject a noise exactly when it can identify it as separate from the target. An invariant that the noise does not share identifies the target.

Each filter here is that one construction, over a different group:
- group the positions that an invariant makes equivalent;
- take the value that the group agrees on;
- the residual is what the group could not predict.

`noise_removed_to_the_bit.py` is that construction run over four noises as one sweep. It prints one table, and thus the four figures sit in the same units, ready for a read against each other. The four paragraphs below are its four rows.

A **coherent** noise repeats. The invariant is POSITION. A hum adds the same short cycle over and over, and its energy gathers into the phase classes of its period. `measure/periodic_energy` reads that period off how far the phase group is above a shuffle. `reference/periodic` builds the phase mean, and the residual is the target with the hum gone.

The **coherent hum** row removes it to the last bit where the target sits orthogonal to the hum's period. This is a comb filter.

An **incoherent impulse** does not repeat. The target that it lands on identifies it. When the target repeats, `measure/shift_agreement` reads its period. `reference/periodic` then restores each corrupted sample from the value that its phase class agrees on. The **incoherent impulse** row removes them to the last bit where each corrupted class keeps a clean majority.

It sweeps two floors. The class breaks at one count when one stuck value fills it, and at another when the impulses scatter across it.

CONTENT identifies a **recurring motif**, and not position. `reference/self_similar` groups the places with the same context around them, and averages their centers. It still recovers a motif at positions with no period between them. The **recurring motif** row is non-local means reached through the same construction. It reads what a comb filter cannot, because it never asked for a period.

NEARNESS identifies an **outlier on a locally flat signal**. `measure/local_outlier` flags a sample that leaves the band that its own neighbors draw. `reference/windowed` replaces it with their median. The **sparse outlier** row is the Hampel filter with its magic number removed. The neighborhood draws the band, and nobody chooses it as a multiple of the median absolute deviation.

It sweeps two floors as well. The median can stop as the right answer in two separate ways: impulses that crowd a window, and a signal that varies under them.

`period_background_and_its_null.py` is the stage three reading under the first two: the phase-mean background at the true period against the same background on a shuffle. The part of the reading that clears the null is visible.

### What these are and are not

Each method runs on a **synthetic positive control built in the script**. Only a signal with a known clean form can prove a full rejection. Each one reports a **drawn null** and a **stated floor**: the noise in exactly the shape of the target, which no instrument can reject. A method with two ways to fail reports two floors. A floor quoted at one setting is a different claim from a floor that moves with a parameter.

Each one runs **two independent routes**. They agree bit-exact where both hold, and split where the data no longer carries an answer. Each shows that the routes can truly disagree. Their agreement is evidence, and not an identity typed twice.

Each also carries a **negative control**. A bit-exact 100% on a matched control proves only that the pipeline has its wires and the arithmetic is exact. It cannot tell a detector from an identity that cancels whatever went in. So each method runs the cases that must **not** read 100% beside the one that must. In the sweep, that is the wrong-reference column next to the matched one.

The method must decline both a signal with no noise and the wrong type of noise. It leaves the signal as it was, or the noise intact.

**A reader will quote the 100%, and the 0% is what licenses it.** These separate a detection of what is present from a cancel of what went in:
- a coherent remover that scores zero on impulses;
- an impulse remover that scores zero on a hum;
- non-local means that scores zero where no context recurs;
- the rank filter that draws no flags on a smooth signal.

Without that arm, a real 100% and an identity's 100% read the same.

The decision boundary is itself drawn, not chosen, and each filter draws it in the terms of its own invariant. The comb filter's is a **band**: the spread of the strongest dispersion ratio over several shuffles, printed beside the live ratio. A marginal single-digit case shows how much margin is the effect, and how much is the draw. Non-local means declines a context that recurs only once, a group of one with no other evidence. The rank filter declines a sample inside the spread its neighbors already show. None of the three is a constant chosen until the output looked right.

The 100% figures are exact on the controls. A reading on a real recording would report the measured reduction, with its floor beside it. A native-C route is the natural way to harden the reconstruction, and this page does not claim it.

### What maps to this engine, and what does not

The filters here are the ones with an identity invariant that the data can draw, and a reader can read exactly. Not every named filter can. The families sort by which of the tree's rules a filter would have to break. The names of the ones that do not fit matter as much as a build of the ones that do.

- **Fit, and have a build here.** The comb and notch (periodic), the impulse consensus, non-local means (self-similarity), and the rank or Hampel outlier filter. Each has an invariant that a group reads and a null draws: position, a target that repeats, content that recurs, local nearness.
- **The matched filter is already here** as the orior, in [`src/python/engine/nbody/orior/sift/`](https://github.com/dstroy0/orior/tree/c5f39d1f495146ba09c19b0707bbb272e6ab0513/src/python/engine/nbody/orior/sift). A subset of
  a pattern's points is a necessary condition over any index set. That is the necessary-condition half of a matched
  filter.
- **Excluded by principle: the model-based filters.** Wiener needs the signal and noise power spectra, and Kalman and the adaptive LMS and RLS filters learn a model from the stream. By construction, this engine has no model, prior or training. These are outside it by what it errors on instead of an assumption, and not by capability.
- **Excluded by the pure-Python constraint: the transform filters.** A low-pass, high-pass or band-pass filter, wavelet thresholds and spectral subtraction all read a frequency basis. That is the dense-array and FFT path that the dependency ban keeps out. The engine's own answer to scale is `partition/coarsen`. It reads at the scale where structure sits, and does not filter a spectrum. A true spectral filter belongs to a numpy port, stated as such.
- **Excluded by no bound: the tuned-tolerance filters.** Each picks a tolerance by judgement:
  - a bilateral filter picks an intensity kernel width;
  - total-variation denoise picks a regularization weight;
  - the classic Hampel picks a multiple of the median absolute deviation.

  Where the tree has a relative, it draws the boundary instead. Non-local means uses an exact context in place of a bilateral bandwidth. The drawn-band outlier filter replaces the MAD multiple.

## The vocalization null is still missing

The stage three script above is a null for a **byte-valued signal at sample scale**. The filters need that. It is **not** the null that a vocalization reading needs, and nobody wrote that one yet. The unit of a vocalization is a call instead of a byte.

A permutation of bytes destroys the calls themselves, instead of their order. That reading needs a null that keeps each call intact and permutes the sequence of calls. Until it exists, a departure measure over segmented calls has no background to be against.

`utils/maint/data/fetch/vocalization_domain.py` and `utils/maint/data/fetch/infrasound_domain.py` fetch the recordings.

**Author:** dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
