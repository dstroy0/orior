# Art

**Purpose:** Read a picture as points with values, recover the geometry of its storage, and reject the noise that a camera adds.
**Scope:** `examples/art/`

| stage         | script                                  | what it answers                                                                           |
| ------------- | --------------------------------------- | ----------------------------------------------------------------------------------------- |
| `1_represent` | `picture_true_size.py`                  | the true dimensions of the stored pictures                                                |
| `1_represent` | `picture_to_corpus.c`                   | a picture as a corpus with one byte of gray for each pixel                                |
| `2_partition` | `morton_squash.c`                       | carrying a plane through one dimension by interleaving its coordinates                    |
| `4_measure`   | `a_picture_returns_its_width.c`         | an image read as a sequence, told nothing, returning its own width                        |
| `4_measure`   | `picture_width_agreement.c`             | whether the two instruments agree on one picture                                          |
| `4_measure`   | `regeneration_limit.c`                  | how much of a set a summary can put back                                                  |
| `4_measure`   | `scale_ladder.c`                        | separating what was made from how it was recorded, across scales                          |
| `4_measure`   | `fixed_pattern_removed_to_the_bit.c`    | fixed-pattern video noise removed to the bit                                              |
| `4_measure`   | `noise_across_formats_and_qualities.c`  | the same removal verified across image formats and types of noise                             |
| `4_measure`   | `classify_reject_recover.c`             | classify the noise on a stack, reject it, return the clean subject with exact uncertainty |

Stages three, five and six are not present for this subject.

## The seven paintings

`python utils/test/harness.py corpora fetch paintings` gives the pictures, from Wikimedia Commons. Then `examples/art/build_art.sh picture_to_corpus build/corpora/art_starry.jpg build/corpora/art_starry.sym` makes the corpus of one of them. Without a corpus, a script leaves that picture out.

The exponents say which files are those of the workbook. Starry Night and Vermeer have its values to 0.01, and Hokusai and Seurat to 0.04. Turner, Whistler and Mondrian are other photographs or other paintings, and their values differ.

## A picture is the case the construction was written for

A picture is a domain whose alphabet is a range of values, and whose arrangement has two dimensions. The engine reads it. Read row by row, the second dimension survives as a periodicity. A pixel and the pixel below it lie one width apart in the sequence. `a_picture_returns_its_width.c` recovers that width from nothing. The other stage-four scripts read the same picture through the rest of the construction.

## Fixed-pattern noise

`fixed_pattern_removed_to_the_bit.c` is the image subject's noise filter. It is the same instrument that the sound denoiser uses, on pictures instead of a waveform. Nobody ported anything between them. `phase_background` and `phase_energy` read points with values, and cannot tell a frame stack from a sound signal. This shows the README's one instrument as it reads the second medium.

Fixed-pattern noise is the coherent noise of a camera, a per-pixel offset the sensor adds to every frame. Read a frame stack frame after frame, and that offset repeats with a period of exactly one frame. It is the coherent-addend case. The fixed pattern is the per-pixel mean across the frames, and the residual is the scene that moves. Where the scene moves everywhere and sits still nowhere, the filter removes the pattern to the last bit.

It runs on a **synthetic positive control** built in the script. Only a known-clean signal can prove a full rejection. It reports a **drawn null**, and **two independent routes** that are shown able to disagree. It also reports a **stated floor**, worth a name because it is why a real fixed-pattern correction needs a dark frame or motion. A scene feature that never moves is a constant per-pixel offset across the stack, the exact shape of the noise. Nothing can tell it apart, and the filter removes it with the noise.

It also carries a **negative control**. A bit-exact 100% proves only that the pipeline has its wires. A stack with no fixed pattern, and a stack corrupted by impulses, must both fall inside the null band and get a decline. The 100% comes only where a fixed pattern is truly present, and not wherever something went in. **A reader quotes the 100%, and the 0% that the wrong noise scores is what licenses it.**

A draw sets the decision boundary, and nobody chooses it. The null is the spread of the strongest ratio over several shuffles. The reading counts only above its top, and the script prints that spread. A marginal case shows how much margin is the effect, and how much is the draw.

The figure is exact on the control. A real stack would report the measured reduction, with that floor beside it. A native-C route is the natural way to harden it, and this page does not claim it.

**The tightest arm, named while it still passes.** The no-pattern arm is the closest call in the whole suite. It sits at about 2.9 inside a band of roughly 1.4 to 3.9, three quarters of the way to the ceiling that it must stay under. A factor decides each other arm: the matched pattern clears the band by more than a hundred times. So if any arm here ever flips, it is this one.

It will flip because eight shuffles happened to draw a low ceiling, and not because the denoiser changed. If you see it fail, look at the band and the draw count before the filter. A wider draw is the first thing to try.

## Across formats and qualities of noise

`noise_across_formats_and_qualities.c` (ART-4-006) runs the same removal along the two axes that a reader asks about next. They are the storage format of the pixels, and the type of noise. It adds no instrument. The detector is `phase_energy`, and the reject is `phase_background`. Those are the same two modules that ART-4-005 used, fed pixels from more places and noise of more types. Every number is exact rational; the only floats are the ones printed.

**A lossless format changes nothing, and a lossy one is a noise source.** The detector reads points with values, and cannot see a container. Write the same synthetic stack to 8-bit PNG, to 16-bit TIFF and to 8-bit RGB PNG, and read it back. It is identical to the bit, and the removal stays at 100%.

JPEG at quality 92 is the exception and the point. Its block quantization depends on the local content. The one fixed pattern added to different frames decodes to a different pattern per frame. The per-pixel mean is no longer the pattern, and the removal reaches 97.82%. That row measures how much noise the format itself put in.

**The exact removal holds for one type of noise, and amplitude decides whether the detector sees it. It does not decide whether the filter removes it.**

The filter removes a coherent additive fixed pattern to the bit at each amplitude, because the arithmetic is exact at each amplitude. Amplitude moves the detector's margin over the drawn null. At amplitude 4 the reading sits at 2.86 inside a band with a top of 7.44, and gets a decline. Only from amplitude 8 up, at 11.84 over 7.45, does it clear the band and remove. The detector does not see a weak pattern, but the filter does not leave it in. That detection limit is the honest signal-to-noise floor.

Each incoherent type gets a decline, and stays almost as it was. Independent per-frame Gaussian is at 1.42%, impulses at 2.33%, and Poisson shot at 2.23%. Each sits inside its own band. A fixed pattern under Gaussian, the mix that a real sensor gives, reports 52.30%. That is the coherent fraction, a measured number between the two, and not 100%.

**Real CTC frames carry the floor.** Real 16-bit fluorescence tiles from Fluo-N2DH-SIM+, read straight from the local zip under `repos/external/datasets`, give two readings. The tile as it is gets a decline. The detector sits at 2.235, below a band with a top of 3.427. That is a real-world negative control, and it shows that the 100% is not free.

The tile with a known fixed pattern added removes it, and reaches 96.83%, not 100%. Real content does not sum to zero at each pixel across the frames.

The shortfall is the floor that the fixed-pattern section named, now shown on real data. A static background is a per-pixel offset across the stack, the exact shape of the pattern, and it leaves with it. This is the measured reduction on real content that the bit-exact control prepared for.

**Running it.** Each frame goes through a real file under `build/art`. The CTC arm also needs the dataset present; fetch it with `python utils/maint/data/fetch/fetch_ctc.py --fetch Fluo-N2DH-SIM+`. Where the zip is absent, that arm prints that it did not run, and each other arm still reports. An argument names another archive.

```
examples/art/build_art.sh noise_across_formats_and_qualities
```

## The proofing filter: classify, reject, recover

`classify_reject_recover.c` (ART-4-007) reads a stack of same-source images. It classifies the noise, rejects it, and returns the clean subject with the uncertainty stated exactly. The uncertainty is zero where two exact routes agree, and flagged where they do not.

The honest core is this. A coherent per-pixel component across a stack is either the subject or the noise. It is the subject when it is the same in each frame. It is the noise when the subject varies and a pattern stays fixed. No measurement on the stack separates them, because the choice of signal is a declaration. Thus the filter takes a mode.

`--mode fixed-pattern` treats the shared component as noise, and subtracts the per-pixel mean. It is exact to the bit where the subject sums to zero at each pixel across the stack. `--mode repeat` treats it as the subject, and keeps it by per-pixel consensus. It is exact where a strict majority of the frames survives. One mode's reject on the other's case erases the answer. The mode is the guard, with no default that guesses.

The controls, run with no arguments, walk both modes across their boundaries. A fixed pattern over a subject that varies recovers the subject to the bit, with zero pixels flagged. Incoherent noise over a subject that varies gets a decline, because it does not clear the drawn null band. Impulses over a repeated subject recover it to the bit by consensus. Incoherent noise over a repeat leaves 54 of 64 pixels flagged. That is the honest statement that an average is not exact recovery where no per-pixel majority exists.

On how far this goes: the reject runs on unbounded integers. It has no size or depth limit and introduces no rounding, and that is where the zero uncertainty lives. The constant that bites is registration, the exact translation that aligns a real stack. For binary thresholded pages, each correlation coefficient stays below the modulus, and the alignment is exact with one prime. Grayscale needs CRT over the three word-lane primes.

The real limit on a set of scanned pages is not a prime but the registration. Pages that drift in size do not align by pixel. Translation alone cannot absorb a scale drift, and scale and rotation registration exist only as a design today. A registered stack gets the exact zero. One that is not gets a measured reduction with its floor.

**Running it.** With `--mode {fixed-pattern,repeat} --in DIR --out DIR`, it runs a real same-size stack. It writes the clean frames or the consensus image, and an uncertainty map. With no arguments it runs the controls.

```
examples/art/build_art.sh classify_reject_recover
```

**Author:** dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
