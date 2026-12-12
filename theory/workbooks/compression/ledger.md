# Ledger

**Purpose:** Every measurement, in the order it was taken, with the samples it ran on, the number, and what it settled. No result is taken twice and none is quoted without its run.
**Scope:** runs of the .kcr codec, its variants, and the measurements of the lower bound it answers to. Samples are named by their id; "the 25" means the first 25 44b6 training samples by name.

## 2026-09-21

## The .kcr codec

| what | samples | result | settles |
|---|---|---|---|
| lifting-transform codec, whole sample as one object | the 25 | 42.0% of raw; every file rebuilt voxel for voxel on the device and pixel for pixel off it | lossless compression of the frames (proved) |

## The residual's code length: radix around a line, rotation, spiral

Stream sizes against the residue as the .kcr writes it, sample 44b6_0113de3b, 340,189,016 bytes. Every alternative was decoded back and checked.

| what | result | settles |
|---|---|---|
| radix around the line of 2, 4, 8 neighbors along x | +13.9, +18.1, +19.7 MB | refuted: the lifting transform already took the spatial correlation |
| along y | +6.4, +11.3, +12.1 MB | refuted |
| along t | +1.35, +2.10, +0.18 MB | refuted: real temporal structure, but the pivot shear costs more than it takes |
| each level's subbands row by row | −1,157,533 bytes | grouping by level helps |
| each level's subbands in shells of squared radius, each shell swept by angle | +658,073 bytes | this is NOT the golden spiral: it sweeps each shell in angle order, neighbor after neighbor, where the golden order (cell_tracking/maint/emit_spiral_table.py) ranks a shell by k(φ − 1) mod 1 so no direction repeats at any prefix. It refutes the angle sweep only; the golden order is untested here |
| 2 along t, each level apart | −1,987,962 bytes | helps on this sample |
| 2, 4, 8 along t rotated onto each level's line | −1.88, −1.63, −1.47 MB | refuted: rotation is worse than no rotation at every n |

## The e − 1 ratio

The ratio of the two savings (pairs along t over rectangles) is 1.717412 on 44b6_0113de3b, near e − 1 = 1.718281.

| sample | rectangles saved | pairs along t saved | ratio |
|---|---|---|---|
| 44b6_0b24845f | 478,803 | −3,970,121 | −8.29 |
| 44b6_0c582fdc | 552,737 | −241,482 | 0.44 |
| 44b6_0db75fae | 268,296 | −19,646,805 | −73.2 |
| 44b6_12dfb391 | 469,282 | −751,835 | −1.60 |

Settles: refuted. The first ratio is a coincidence, and pairing along t hurts on max samples.

## 2026-09-23

## A synthetic test of the lower bound

A synthetic set with a known generator, against which every code length can be checked: 32 frames of 32 × 32 (32,768 voxels); each voxel's noise is Binomial(2s + 16, ½), drawn as the popcount of xorshift64 bits, where s is a disc of signal peaking at 40; a fixed-pattern offset in [0, 8) per pixel. Raw is 7 bits a voxel. Every length is the bit length of an exact integer (a product of binomial coefficients, or a multinomial), with no float. The script is scratch (`experiment.py`), not in the tree.

| what | samples | result | settles |
|---|---|---|---|
| raw | the synthetic set | 229,376 bits | the reference |
| 1. the true bound: the generating model, told its parameters | the synthetic set | 120,441 bits | the bound for this source |
| 2. ours: per pixel, the offset and the spread fitted by exact code length in one pass, 9 bits of parameters a pixel counted in | the synthetic set | 128,805 bits, 7% above the true bound, all of it the parameters | the functionals reach the bound, less what stating them costs |
| 3. theirs: the previous frame as the prediction, one global table of residues coded enumeratively | the synthetic set | 144,386 bits | |
| 4. theirs taken through our functionals: the frame differences coded per pixel by exact length | the synthetic set | 145,093 bits | a model that differences frames doubles the noise it must code; our functionals do not rescue it |
| 5. the shortest of 2, 3 and 4 | the synthetic set | 128,805 bits: row 2 | any model is a candidate, and the pipeline retains the shortest; the bound it reaches is ours |
| 6. the noise reverse engineered: the xorshift seed solved from the parity of each voxel's noise, by one GF(2) elimination | the synthetic set | the seed recovered exactly; 0 of 32,768 parity bits wrong when rebuilt | noise from a linear generator is 64 bits and a program, not a bound |
| 7. the same solver on os.urandom noise | the synthetic set | 16,346 of 32,768 wrong: half, a coin | true noise has no seed to find; what remains is the bound |

## The noise floor on 44b6_0113de3b

Read from the frames through `cell_tracking/maint/zarr_frames.py`, about 78 s a read. The scripts are scratch (`linear_complexity.py`, `conditional_floor.py`, `photon_transfer.py`, `coherence.py`), not in the tree. The tables in full, and the algebra behind each reading, are in [compression_table.md](compression_table.md).

| what | samples | result | settles |
|---|---|---|---|
| Berlekamp–Massey controls | os.urandom, 512 × 256 bits and 2,048 × 100; xorshift64, 64 seeds × 256 bits | urandom mean L 128.25 and 50.19, 0 low; xorshift L = 64 on all 64 | the test separates a linear generator from random bits every time |
| linear complexity, bits 0 to 5 | 44b6_0113de3b: 4,109 voxels in time (n 100), 1,024 rows of frame 50 (n 256), 4 raster runs (n 8,192) | mean L 50.22 to 50.24, 128.14 to 128.26, 4,096 to 4,097; 0 low in every direction | the low six bit planes carry no linear generator; indistinguishable from os.urandom (nonlinear generators untested) |
| linear complexity, bits 6 to 11 | the same | in time, mean L falls 48.72 → 43.48 → 36.68 → 26.56 → 19.43 → 1.79, low 201 → 4,024; along rows from bit 7 | structure begins at bit 6; bit 11 is almost constant |
| noise variance by signal level, from successive frame differences | 44b6_0113de3b, 4,109 voxels × 100 frames, by mean decile | from σ 7.6 at level 47.2 (variance / mean 1.22) to σ 218.7 at level 523.0 (variance / mean 91.43) | variance grows far faster than shot noise above the dimmest decile: the frame-to-frame change there is mostly cells moving, which the tracks predict |
| the conditional noise floor, motion left in | the same | 7.403 bits a voxel (46.3%) by each voxel's σ; 7.687 (48.0%) by empirical counts per σ bin | an upper bound for a temporal-only model; above the stream's 6.49 |
| one frame alone against its 4 neighbors, zeroth-order | frame 50, 462,400 voxels | 6.287 bits a voxel (39.3%) | a reference only: it uses neighbors on both sides, and no coder can spend it |
| the shot-limited noise floor, first estimate | extrapolated from the dimmest decile: variance = 1.22 × level at every decile | about 6.00 bits a voxel, 37.5% of raw | superseded by the two rows below |
| the photon transfer curve, motion removed in time | 44b6_0113de3b, 41,528 voxels (every 101st) × 99 differences, each binned by its pair's level; σ from the median absolute deviation | variance / level 1.15 to 1.35 from level 24 to 104, first and second differences agreeing; 1.55 at 120, 3.17 at 312, 45.85 at 504, a plateau near 170,000 past 700 | shot noise in the dim range; above 120 the change is in max frames, and the median cannot take it; the all-bins fit (138.4 × level − 23,437, 4.97 bits) is not a curve and is discarded |
| the same, structure removed by neighbor differencing | 44b6_0113de3b, 10 frame pairs of whole frames, 41,943,040 voxel-frames; the frame difference against its x, y and z neighbors | corr(d, d_x) 0.007 at level 24, 0.348 at 104, 0.680 at 200, 0.985 at 1000; var(d − d_x) / 4 at 1.17 to 1.23 × level from 40 to 200; fitted variance = 1.162 × level + 2.46 | the bright excess is structure instead of noise; the noise is shot at gain 1.162 with read noise about 1.6 and no dark offset; the z correlation of 0.12 at the dimmest levels is not explained |
| F4, measured | the same | 5.902 bits a voxel (36.9%) by the photon transfer line; 5.979 (37.4%) less the x neighbor, robust; 6.008 (37.6%) best axis, plain; 6.913 (43.2%) structure in | one frame given everything else costs 5.90 bits a voxel; the stream's 6.49 is 0.59 above it: 3.7 points of raw, about 310 KB a frame |

## The noise floor on the 25 samples

The same two passes on the other 24; the per-sample table is in [compression_table.md](compression_table.md), and each reading cites its identity there.

| what | samples | result | settles |
|---|---|---|---|
| the photon transfer curve, motion removed in time | the other 24, 4 at a time, 714 s, 0 failed | the per-bin robust noise floor, structure partly in: 5.289 (44b6_341df25f) to 8.422 bits a voxel (18ced818) | the time pass alone cannot part structure from noise on bright samples; superseded by the coherence pass |
| the same, structure removed by neighbor differencing | the other 24, 2 at a time, 874 s, 0 failed | gain 0.821 to 1.162, mean 0.986; intercept −11.74 to 21.08, near zero on max; shot-only F4 5.085 to 6.973 bits a voxel, mean 6.229 (38.9%); the neighbor bound mean 6.243 (39.0%); structure in, mean 7.215 (45.1%) | one sensor noise model across the dataset, about one count a photon; the dataset's noise floor is 38.9% of raw, 3.1 points (0.492 bits a voxel, about 645 MB) under the compressed files' 42.0% |
| the constant regions against the photon transfer line | 44b6_0db75fae, 267148e4, 5740d24b | the neighbor bound 32.9%, 32.6%, 36.9% under the shot-only 34.5%, 35.6%, 38.4% | voxels that never change cost nothing, and the photon transfer line does not see them; the three are the engine ledger's constant-region samples |
| dim noise correlated in space | the 25, corr x of the frame difference at level 40 | below 0.11 on 21 samples; 0.761 on 44b6_267148e4, 0.354 on 668e0cc7, 0.150 on 5740d24b | a spatially correlated noise category on those three, not identified |
| bent fits | 44b6_12dfb391, 53f95252 | intercepts −11.74 and 21.08 | a straight line is not quite their law between level 40 and 200 |

## 2026-12-11

## The context coder kcr against outside codecs, on frame differences

The coder is `includes/codecs/kcr`. It codes the coefficients of the tower in contexts of their coded neighbors and their parent. Or it predicts each sample from its coded neighbors and codes the residual. A frame takes the shorter of the two, and one byte says which. The samples are luma frames that a video decoder wrote. Thus the differences carry the block structure of that video codec, and they are no sensor's noise.

Each set is 33 frames and their 32 differences, frame t + 1 less frame t. Each codec reads the same differences, offset by 2^b into b + 1 bits. Each codec ran on one thread of a Raspberry Pi 5, and no other job ran at the time. The decoder of each codec read each output back, and each matched its input byte for byte.

MB/s is the input's bytes, two a sample, over the wall time, on the nature film. Peak MB is the largest resident set of one encode on the nature film. The scripts are scratch, and they are not in the tree.

| codec | nature film, 1920 × 1080, 8 bits | drama, 1920 × 1080, 10 bits | animation, 640 × 360, 8 bits | encode MB/s | decode MB/s | peak MB |
|---|---|---|---|---|---|---|
| the engine's Rice code, on the host | 3.1241 | 4.8382 | 2.1884 | | | |
| kcr, three token models mixed | 2.3134 | 4.3308 | 0.5631 | 6.6 | 11.1 | 18.2 |
| kcr, one token model | 2.3229 | 4.3470 | 0.5686 | 9.9 | 15.7 | 18.2 |
| JPEG XL lossless, effort 7 | 2.2672 | 4.3172 | 0.5996 | 2.0 | 16.4 | 325.5 |
| JPEG XL lossless, effort 9 | 2.2524 | 4.2913 | 0.5936 | 0.6 | 16.4 | 325.5 |
| HTJ2K, OpenJPH, 5 levels, reversible | 2.7920 | 4.7745 | 0.7819 | 68.4 | 104.3 | 6.6 |
| FFV1 level 1, range coder, a key frame each 32 | 2.4165 | 4.4939 | 0.6945 | 58.0 | 50.9 | 471.8 |
| FFV1 level 1, each frame a key frame | 2.4367 | 4.5397 | 0.7707 | 57.3 | 50.7 | 471.7 |
| zstd --ultra -22 --long=27 | 3.4382 | 6.5588 | 0.9140 | 0.7 | 380.5 | 867.1 |

Bits a pixel, but the last three columns.

| what | samples | result | settles |
|---|---|---|---|
| kcr against the engine's Rice code | the three sets | 26%, 10% and 74% fewer bits | measured: most of the coder's share of the gap is the Rice code's; F2 is not measured |
| kcr against JPEG XL lossless, effort 9 | the two sets of 1920 × 1080 | 2.7% and 0.9% more bits; 11.8 and 8.8 times the encode speed; 0.68 and 0.59 times the decode speed | measured: JPEG XL stays ahead on size |
| kcr against JPEG XL lossless, effort 7 | the same | 2.0% and 0.3% more bits; 3.4 and 3.1 times the encode speed | measured |
| the tower against the predictor | each frame of the three sets | the predictor is shorter on each frame of the nature film and the animation, and the tower on each frame of the drama | measured: the tower takes the frames of the widest noise |
| each floor of the tower on the animation | 32 differences | 0.626 bits a pixel with no floor, 0.711 with every floor | refuted for flat frames: each floor costs bits there |
| the mix of three token models | the first 8 differences of each 1080p set; the encode time on the two whole sets | 0.34% fewer bits on each; 1.50 and 1.60 times the encode time | measured |
| seven subpredictors where four were | the same | 0.05% to 0.14% fewer bits | measured |
| the weighted predictor's expected error as the context | the same | 0.06% fewer bits on the nature film, 0.16% more on the drama | refuted |

## The same codecs on photographs

The gray sets of imagecompression.info/test_images: 15 photographs at 8 bits, 15 at 16 bits and 12 at 16 bits linear, from 3 to 39 megapixels, no differences. Each codec ran as above, on one image at a time.

| set | kcr, mixed | JPEG XL effort 7 | FFV1 level 1 | HTJ2K | zstd -19 | kcr encode MB/s | JPEG XL encode MB/s | kcr peak MB |
|---|---|---|---|---|---|---|---|---|
| 8 bits | 3.2854 | 3.2319 | 3.2539 | 3.7564 | 4.4292 | 2.7 | 1.4 | 316.2 |
| 16 bits | 10.8936 | 10.9086 | 11.5328 | 11.6549 | 14.1781 | 2.0 | 1.9 | 353.2 |
| 16 bits, linear | 9.1291 | 9.2610 | 9.5667 | 9.8698 | 12.3385 | 2.4 | 1.3 | 345.2 |

| what | samples | result | settles |
|---|---|---|---|
| kcr against JPEG XL lossless, effort 7, on photographs | the three gray sets | 1.7% more bits at 8 bits, 0.1% fewer at 16 bits, 1.4% fewer at 16 bits linear | measured: the contexts of kcr fit differences and wide samples, and not 8-bit photographs |
| the build that the 16-bit rows come from | 9 of the 27 photographs at 16 bits | the measured build divided by zero in its weighted predictor on these 9, where every subpredictor's error passed 2^15 (UBSan, kcr.c line 899); aarch64 gave 0 and each stream still read back | measured: the 16-bit kcr rows are from the build that the tree holds, which weighs the subpredictors alike there; each other stream of either build is the same byte for byte |
| the peak memory of kcr | the largest photograph, 7216 × 5412 | 353 MB, about 9 bytes a pixel: the samples, the tower's copy and the two coded outputs | measured: a coder of rows, with no copy of the frame, is not built |

## F2 and F3 on the frame differences, against the Rice code and kcr

The samples are the same three sets of 32 differences. Each difference is one lattice, lifted as kcr lifts it. The tool takes each bound per difference and adds them. F2 groups the coefficients by floor and by subband, as C0 counts them. F3 groups the values that kcr codes by the context of its first token model.

The tool records each value from the coder itself. Thus the contexts are the shipped ones. "+ counts" adds the bits that state each group's counts, over the values between the group's least and greatest. The log-factorials come from lgammal in quad precision. Thus each bound is within a small part of a bit of the exact integer's length. C0's exact method is still not built.

| bits a pixel | nature film | drama | animation |
|---|---|---|---|
| H0 of each difference, summed | 4.4707 | 7.1285 | 1.0744 |
| the Rice code: block 64, escape 24, as the engine has it | 3.1085 | 4.8225 | 2.1725 |
| the Rice code, the same, each floor's subbands in order | 3.1032 | 4.8233 | 2.1662 |
| the Rice code at the best of 30 blocks and escapes | 3.1055 (64, 32) | 4.7928 (32, 32) | 1.9991 (16, 32) |
| F2 by floor | 3.1063 | 4.9951 | 1.0121 |
| F2 by floor, + counts | 3.1143 | 5.0144 | 1.0545 |
| F2 by subband | 3.0884 | 4.9568 | 0.9977 |
| F2 by subband, + counts | 3.1045 | 4.9941 | 1.0809 |
| kcr, the tower path | 2.4685 | 4.3307 | 0.6847 |
| F3 in the tower path's first contexts | 2.4522 | 4.3129 | 0.5825 |
| the same, + counts | 2.5114 | 4.4070 | 0.7282 |
| kcr, the plane path | 2.3133 | 4.3753 | 0.5625 |
| F3 in the plane path's first contexts | 2.3123 | 4.3270 | 0.5216 |
| the same, + counts | 2.3343 | 4.3609 | 0.5984 |

| what | samples | result | settles |
|---|---|---|---|
| the Rice code against F2 | the three sets | at F2 on the nature film, 3.5% under F2 by floor on the drama, twice F2 on the animation | measured: on frames with motion, the Rice code is at its class's bound; its own share of the gap is small there |
| the Rice code's block and escape | 30 settings, the three sets | the best saves 0.1%, 0.6% and 8.0% against 64 and 24 | measured: the constants of the audit are near their best on the 1080p sets; a block of 16 helps the frames of zeros |
| kcr against F3 in its own contexts | the three sets | each path is under F3 + counts, and within 0.04% to 1.1% of F3 on the 1080p sets | measured: kcr's adaptive code is at its contexts' bound; more bits come off only from contexts that know more |

## Contexts that know more, priced before any coder change

Each candidate key groups the residuals that kcr's plane path codes, and its price is F3 + counts. The tool records each residual and each context from the shipped coder, and a record's index is its pixel. A key that knows more pays for it in counts. Thus a key helps only where its price is under the coder's own key's.

| key, against the coder's own (class × bucket) | nature film | drama | animation |
|---|---|---|---|
| the coder's own, F3 + counts | 2.3343 | 4.3609 | 0.5984 |
| bucket × the lengths of the west and north residuals | +1.52% | +0.81% | +2.62% |
| × on the grid of 8 pixels | +0.12% | +0.11% | +0.56% |
| × the length of the residual at the same pixel in the difference before | −1.21% | −0.13% | −1.78% |
| × the sign of the prediction | −0.19% | +0.17% | −0.32% |
| × the grid × the residual before | −0.96% | +0.17% | −1.70% |
| × the place in the block of 8 × 8 (64 places) | +2.75% | +2.96% | −9.19% |
| the bucket alone | +1.09% | +0.04% | +0.36% |

| what | samples | result | settles |
|---|---|---|---|
| the place in the block of 8 × 8 | the three sets | −9.19% on the animation, +2.75% and +2.96% on the 1080p sets | refuted as a key for decoded video: the gain is the animation's own pattern, and it costs bits on the others |
| the residual before, at the same pixel | the three sets | −1.21%, −0.13% and −1.78% | measured: the one key that helps on each set; it is not in the coder |
| keys from the coder's own neighbors | the three sets | none takes more than 1.8% | measured: the 2.7% to JPEG XL on the nature film needs a better predictor or splits that each frame learns, and no key of this list |

## JPEG XL's predictor in kcr

kcr's plane path takes JPEG XL's self-correcting predictor, libjxl's algorithm and lossless16 constants in exact integers. Each frame takes the shortest of three coders: the tower, kcr's weighted predictor and JPEG XL's predictor. The stream also gives each frame the residuals of the frame before, where the plane path coded that frame. Thus the stream's frames each need the frame before them, as FFV1's frames with a key frame each 32 do.

The harness, the inputs and the other codecs' rows are those of the first table of this date. Each output read back byte for byte. The build is the tree's commit 0520a3e34.

| bits a pixel | nature film | drama | animation | encode MB/s | decode MB/s | peak MB |
|---|---|---|---|---|---|---|
| kcr, the stream, mixed | 2.2429 | 4.2764 | 0.5613 | 3.6 | 8.6 | 170.1 |
| kcr, each frame alone, mixed | 2.2591 | 4.2955 | 0.5631 | 3.6 | 8.5 | 35.7 |
| kcr, each frame alone, one token model | 2.2684 | 4.3063 | 0.5686 | 4.8 | 10.9 | 35.7 |
| kcr before this predictor, each frame alone, mixed | 2.3134 | 4.3308 | 0.5631 | 6.6 | 11.1 | 18.2 |
| JPEG XL lossless, effort 9 | 2.2524 | 4.2913 | 0.5936 | 0.6 | 16.4 | 325.5 |
| JPEG XL lossless, effort 7 | 2.2672 | 4.3172 | 0.5996 | 2.0 | 16.4 | 325.5 |

| photographs, bits a pixel | 8 bits | 16 bits | 16 bits, linear | kcr encode MB/s, 8 bits | kcr peak MB |
|---|---|---|---|---|---|
| kcr, mixed | 3.2337 | 10.8664 | 9.1190 | 1.5 | 758.2 |
| kcr, one token model | 3.2483 | 10.8518 | 9.1085 | 2.2 | 757.8 |
| JPEG XL lossless, effort 7 | 3.2319 | 10.9086 | 9.2610 | 1.4 | 380.4 |
| FFV1 level 1 | 3.2539 | 11.5328 | 9.5667 | 11.9 | 2229.9 |

| what | samples | result | settles |
|---|---|---|---|
| JPEG XL's predictor in kcr, each frame alone | the three sets | 0.30% and 0.10% more bits than JPEG XL effort 9 on the 1080p sets, 5.1% fewer on the animation; 6 times its encode speed and half its decode speed | measured: the predictor took most of the gap; JPEG XL stays ahead by a small part of a percent on frames alone |
| the residual of the frame before, in the stream | the three sets | 0.42%, 0.35% and 5.4% fewer bits than JPEG XL effort 9 | measured: kcr is ahead of every codec of the table on the frame differences, with each frame then needing the one before |
| kcr against JPEG XL effort 7 on photographs | the three gray sets | 0.06% more bits at 8 bits, 0.39% fewer at 16 bits, 1.5% fewer at 16 bits linear | measured: the 8-bit gap of 1.7% is gone; one token model codes the 16-bit sets shorter than three |
| the cost of the three coders | the nature film and the photographs | the encode speed falls from 6.6 to 3.6 MB/s, and the peak memory doubles, to 758 MB on the largest photograph | measured: each candidate keeps its whole output; a coder that keeps only the shortest so far is not built |
| a coder that keeps only the shortest output so far, and a stream that reads one frame at a time | the three sets and the three gray sets, the same harness | each output the same byte for byte; the peak falls to 19.2 MB a 1080p frame and 46.6 MB a stream encode, against JPEG XL's 325.5 MB; on photographs to 332.8, 407.2 and 391.8 MB, against JPEG XL's 226.3, 364.4 and 380.4 MB | measured: kcr's memory is a small part of JPEG XL's on frames; on large photographs the samples as ints and the tower's copy hold it above JPEG XL's |

## A microscope's frames: Fluo-N2DL-HeLa

The samples are the Cell Tracking Challenge's training set Fluo-N2DL-HeLa, sequence 01, frames 0 to 32: HeLa nuclei under a fluorescence microscope, 1100 × 700, 16 bits a sample. The samples run from 32995 to about 36800. The differences reach 3813, and the harness codes them at 12 bits. These are a sensor's frames, with its shot noise in them, and no video codec touched them. The harness, the settings and the read back are those of the first table of this date.

| the differences, bits a pixel | bits a pixel | encode MB/s | decode MB/s | peak MB |
|---|---|---|---|---|
| kcr, each frame alone | 5.5834 | 2.1 | 7.2 | 8.7 |
| kcr, the stream | 5.5832 | 2.2 | 7.3 | 16.1 |
| FFV1 level 1, a key frame each 32 | 5.6716 | 27.6 | 23.9 | 205.2 |
| JPEG XL lossless, effort 9 | 5.6747 | 0.6 | 14.5 | 43.4 |
| JPEG XL lossless, effort 7 | 5.7120 | 1.7 | 14.2 | 39.5 |
| FFV1 level 1, each frame a key frame | 5.7540 | 28.0 | 23.4 | 205.2 |
| the engine's Rice code | 5.8549 | | | |
| HTJ2K | 6.1708 | 51.9 | 78.0 | 6.2 |
| zstd --ultra -22 --long=27 | 6.8048 | 0.7 | 217.7 | 744.0 |

| the frames themselves, 1 to 32, bits a pixel | bits a pixel |
|---|---|
| kcr, each frame alone | 5.0944 |
| kcr, the stream, each frame with the frame before as the plane path's reference | 5.0943 |
| JPEG XL lossless, effort 7 | 5.1918 |
| FFV1 level 1, each frame a key frame | 5.2493 |
| HTJ2K | 5.6591 |

| what | samples | result | settles |
|---|---|---|---|
| kcr against every codec of the table, on the differences | the 32 differences | 1.6% under FFV1 and JPEG XL effort 9, 2.3% under effort 7, 4.6% under the Rice code | measured: on a sensor's frames kcr is the shortest; the tower path codes each frame |
| the noise floor of the differences, F4 by C5, C7 and C8 | the 32 differences, every pixel, 64 bins of level | 5.2144 bits a pixel; the noise is σ² of the x neighbor's difference, a robust spread, per bin | measured, an estimate: kcr is 0.37 bits a pixel above it, 7% |
| the frames themselves against their differences | the 32 frames | 5.0944 bits a pixel against 5.5834, 8.8% fewer; under the differences' own F4 | measured: a difference doubles the noise (C3), as row 4 of the synthetic test says; on a sensor's frames the frames code shorter than their differences |
| the noise floor of the frames | the same | about 4.71 bits a pixel, half a bit under the differences', since a frame holds σ² and a difference 2σ² | an estimate: kcr is 0.38 bits a pixel above it, 8% |
| the tower's floors on the differences | the 32 differences | 1 floor 5.5644, 2 floors 5.5650, 3 floors 5.5739, every floor 5.5832 | measured: noise takes no gain from the deep floors; kcr_tower_limit and the coder tower1 are built from this |
| the frame before, through the plane path's reference | the frames | the plane path from 5.3174 to 5.2655 with a 3 × 3 mean of the reference; the tower path stays at 5.0944 and codes each frame | measured: the reference helps the plane path, and the tower path is shorter on these frames still |
| the frame before, through the tower's coarse floors | the frames, the split at each floor from 0 to 6 | the best, from floor 4, 5.0916 against 5.0942 | refuted: the coarse floors of a cell that moves hold little that the frame before knows |
| the signal level as a context of the tower path, priced as F3 + counts | the frames, 8 bins of level | 0.17% fewer bits | refuted as a gain worth its tables: the bucket of the neighbors already follows the noise of each level |
| a second estimate of each probability after the mix, 33 bins a context | the animation and the first 8 differences of each 1080p set | +0.02%, +0.09% and −0.14% | refuted: the mix is already near its contexts' bound |

## The tower's wavelet

The tower path lifted by four integer wavelets, each written as lifting steps in the form of the engine's TowerLiftingStep. The 5/3 written as steps gives the built-in 5/3's coefficients value for value. The tower path of kcr alone codes each set, each frame or photograph alone, and each reads back sample for sample.

| tower path, bits a pixel | 5/3 | Haar, the S transform | 9/7-M | 13/7 | the best against the 5/3 |
|---|---|---|---|---|---|
| HeLa, the frames | 5.0942 | 5.3125 | 5.0682 | 5.0576 | −0.72% |
| HeLa, the differences | 5.5832 | 5.7834 | 5.5591 | 5.5475 | −0.64% |
| the nature film, the first 8 differences | 2.2170 | 2.4546 | 2.1752 | 2.1779 | −1.89% |
| the drama, the first 8 differences | 3.9841 | 4.3909 | 3.8803 | 3.8835 | −2.61% |
| the gray photographs at 8 bits | 3.3487 | 3.6814 | 3.2907 | 3.2743 | −2.22% |
| the gray photographs at 16 bits, linear | 9.1981 | 9.5457 | 9.1891 | 9.1917 | −0.10% |

| what | samples | result | settles |
|---|---|---|---|
| a four-tap prediction in place of the 5/3's two taps | the six sets | 9/7-M or 13/7 is shorter on each, by 0.1% to 2.6% | measured: kcr_tower_ruleset gives both; on the drama's differences the tower with 9/7-M is 1.4% under kcr's plane path with JPEG XL's predictor |
| Haar, the S transform | the six sets | 3.6% to 10.7% more bits than the 5/3 | refuted: the shortest filter loses on noise and on structure alike |

## kcr with the four-tap wavelets in its choice

bench_kcr's select now takes the shortest of four coders a frame: the tower with 9/7-M, the tower with 13/7, kcr's weighted predictor and JPEG XL's predictor. The stream also gives the plane path the frame before as its reference. The harness, the inputs and the other codecs' rows are those of the tables above. Each output reads back byte for byte. The build is the tree's commit b39239d54.

| bits a pixel | kcr, each frame alone | kcr, the stream | the same before the wavelets, each frame alone | JPEG XL, the reference row |
|---|---|---|---|---|
| the nature film, differences | 2.2591 | 2.2429 | 2.2591 | effort 9: 2.2524 |
| the drama, differences | 4.2016 | 4.2015 | 4.2955 | effort 9: 4.2913 |
| the animation, differences | 0.5631 | 0.5634 | 0.5631 | effort 9: 0.5936 |
| HeLa, differences | 5.5476 | 5.5475 | 5.5834 | effort 9: 5.6747 |
| HeLa, the frames themselves | 5.0578 | | 5.0944 | effort 7: 5.1918 |
| gray photographs, 8 bits | 3.1981 | | 3.2337 | effort 7: 3.2319 |
| gray photographs, 16 bits | 10.7446 | | 10.8664 | effort 7: 10.9086 |
| gray photographs, 16 bits, linear | 9.1002 | | 9.1190 | effort 7: 9.2610 |

| what | samples | result | settles |
|---|---|---|---|
| kcr with the four-tap wavelets, each frame alone | the eight sets | under JPEG XL on each but the nature film: 2.1% on the drama, 2.2% on HeLa's differences, 2.6% on HeLa's frames, 1.0% to 1.7% on the photographs; the nature film stays 0.30% over effort 9 | measured: the 8-bit photographs, 0.06% over JPEG XL before, are now 1.0% under |
| the cost of four coders with four taps | the same | the encode falls to 1.6 MB/s on the drama and 0.8 to 1.0 MB/s on the photographs, against JPEG XL effort 7's 1.4 to 1.9 MB/s there; with one token model 2.5 and 1.4 to 1.7 MB/s | measured: on photographs kcr now encodes slower than JPEG XL effort 7 |
| the frame before as the plane path's reference, in the stream | the animation | 0.5634 bits a pixel against 0.5613 with the residuals alone | refuted on this set: the weighted predictor with the reference takes the frames there and codes them 0.4% longer |
| the weighted predictor with the reference and without it, frame by frame | the animation's 32 differences, the stream | with the reference, longer on each of the 32 frames, 31,998 bytes against 31,874 on frame 1; without it, the stream is 517,307 bytes against 519,268 | measured: the reference never pays on this set, and the stream does not try the plane path without it; the 0.4% is that |

## Choosing the coder from a band of rows

Each coder codes a band of rows from the middle of a frame, and the shortest of them names the coder for the whole frame. The regret is that coder's size on the whole frame over the shortest coder's, less 1. The candidates are select's four: the tower with 9/7-M and with 13/7, kcr's weighted predictor and JPEG XL's predictor. The tool is scratch (`band_select.c`), and it codes each sample as `kcr enc` does.

| band of rows | HeLa, frames and differences | animation | nature film | drama | photographs, 8 bits | 16 bits | 16 bits, linear |
|---|---|---|---|---|---|---|---|
| 32 | 32 of 32 each, 0% | 32 of 32, 0% | 32 of 32, 0% | 32 of 32, 0% | 12 of 15, +2.18% | 10 of 15, +0.22% | 7 of 12, +0.33% |
| 64 | 32 of 32 each, 0% | 32 of 32, 0% | 32 of 32, 0% | 32 of 32, 0% | 13 of 15, +0.06% | 11 of 15, +0.16% | 8 of 12, +0.32% |
| 128 | 32 of 32 each, 0% | 32 of 32, 0% | 32 of 32, 0% | 32 of 32, 0% | 13 of 15, +0.06% | 10 of 15, +0.18% | 8 of 12, +0.10% |

Each cell: the frames where the band names the whole frame's coder, and the regret over the set.

| what | samples | result | settles |
|---|---|---|---|
| a band of rows names the coder, on frame differences and a sensor's frames | HeLa, the animation, the nature film and the drama, 160 frames | the whole frame's coder on each frame at 32, 64 and 128 rows; the band's four coders take 3% to 5% of the time of four on the whole frame at 32 rows on 1080p and HeLa, 10% on the animation | measured: on these frames 32 rows choose as well as the whole frame |
| the same, on photographs | the three gray sets | 2 to 5 photographs of each set take another coder; the regret is 0.06% to 2.18% | refuted for photographs: one band from the middle does not show the whole photograph; a wider band is no better at 128 rows than at 64 on the 16-bit set |
| the count of the linear set | imagecompression.info's gray16bit_linear.zip | 12 photographs and readme.txt | the table's 13 was the archive's file count; the bits a pixel of the set are of the 12 |

## Where the tower path's bits go

The coder counts the bits of each decision by its part of a value. The parts are the token, the two mantissa bits that take models, the mantissa bits at even odds, and the sign. The tower path lifts by 9/7-M, and each frame codes alone. HeLa's totals are those of the wavelet table above, to the last digit.

| bits a pixel | token | mantissa, modeled | mantissa, even | sign | total |
|---|---|---|---|---|---|
| HeLa, the frames | 2.2862 | 1.4167 | 0.4696 | 0.8957 | 5.0682 |
| HeLa, the differences | 2.3532 | 1.5625 | 0.7308 | 0.9126 | 5.5591 |
| the drama, the differences | 2.0001 | 1.0392 | 0.4427 | 0.7195 | 4.2015 |
| the animation, the differences | 0.3489 | 0.1405 | 0.1103 | 0.1050 | 0.7048 |

| what | samples | result | settles |
|---|---|---|---|
| bits a decision | HeLa's frames, the drama and the animation | a token decision 0.26 to 0.60 bits; a modeled mantissa bit 0.96 to 0.98; a sign 0.91 to 0.97 | measured: the mantissa and the sign are near a coin; the token holds about half the bits and most of what a model can take |
| the mantissa models by 8 groups of the bucket | the same | 0.05% fewer bits on HeLa, 0.16% fewer on the drama, 0.11% more on the animation | refuted: the gain is not worth the tables |
| a third mantissa bit by a model, as a tree of 7 nodes | the same | 0.00% on HeLa, 0.02% and 0.17% more bits on the drama and the animation; with the bucket's groups, longer than two bits with them on each | refuted: the third bit is as near a coin as the bits under it |
| the tower's sign by the parent's sign, and by the parent's and the first sibling's together | the same | 0.006% to 0.11% more bits by the parent's, 0.016% to 0.21% more by the two | refuted: on these sets neither sign tells the sign coded, and the contexts they add learn slower |

## The rates of the probabilities and the mixer, and the sibling subbands

The tower path alone, measured as in the table above. Each change codes against the coder of commit 38a4a9373: fast rate 4 and slow rate 7, as shifts, and a mixer that learns at shift 14. A sibling is a subband of the same floor coded before this one. Its coefficient at the same place joins the bucket's sum at the weight named.

| tower path, against the coder before | HeLa, the frames | the drama | the animation |
|---|---|---|---|
| fast 3 | +0.45% | +0.28% | +0.21% |
| fast 5 | −0.25% | −0.12% | −0.03% |
| slow 6 | +0.23% | +0.24% | +0.23% |
| slow 8 | −0.13% | −0.13% | −0.07% |
| fast 5, slow 8 | −0.36% | −0.24% | −0.09% |
| fast 6, slow 9 | −0.53% | −0.33% | −0.01% |
| fast 6, slow 10 | −0.56% | −0.36% | +0.09% |
| fast 7, slow 10 | −0.61% | −0.36% | +0.17% |
| mixer at shift 13 | −0.02% | −0.01% | −0.11% |
| mixer at shift 15 | +0.06% | +0.09% | +0.18% |
| siblings at weight 1, 2, 4, 8 | −0.01% to −0.02% | −0.12% to −0.21% | −0.40% to −0.95% |
| fast 6, slow 9, siblings at 4, mixer at 13 | −0.56% | −0.58% | −0.99% |

| what | samples | result | settles |
|---|---|---|---|
| slower rates | the three sets | shorter on each to fast 6 and slow 9; past them the animation begins to lose | measured: every rate the coder had was too fast for these sets |
| the sibling subbands in the bucket | the same | 0.21% fewer bits on the drama and 0.77% on the animation's tower at weight 4, HeLa unchanged | measured: the gain is on the decoded video; HeLa's shot noise takes none |
| the three together, through select, each frame or photograph alone, each read back byte for byte | the eight sets | 0.22% to 0.58% fewer bits on each set; on the nature film 2.2467 bits a pixel, under JPEG XL effort 9's 2.2524 | measured: the build of the next date takes all three |

## 2026-12-12

## The build of commit cbaa21f3a

kcr takes fast rate 6, slow rate 9, a mixer at shift 13 and the sibling subbands in the tower's bucket at weight 4. The harness, the inputs and the other codecs' rows are those of the first table of 2026-12-11.

On the five sets that the harness coded, the build's sizes match the scratch build's of the date before byte for byte. HeLa's frames and the two 16-bit photograph sets take the scratch build's sizes. Each output reads back byte for byte. Other jobs ran on the machine during the encode and decode times. Thus the ledger does not enter them.

| bits a pixel | kcr, each frame alone | kcr, the stream | the build before, each frame alone | JPEG XL, the reference row |
|---|---|---|---|---|
| the nature film, differences | 2.2467 | 2.2271 | 2.2591 | effort 9: 2.2524 |
| the drama, differences | 4.1772 | 4.1772 | 4.2016 | effort 9: 4.2913 |
| the animation, differences | 0.5618 | 0.5621 | 0.5631 | effort 9: 0.5936 |
| HeLa, differences | 5.5169 | 5.5168 | 5.5476 | effort 9: 5.6747 |
| HeLa, the frames themselves | 5.0294 | | 5.0578 | effort 7: 5.1918 |
| gray photographs, 8 bits | 3.1869 | | 3.1981 | effort 7: 3.2319 |
| gray photographs, 16 bits | 10.7034 | | 10.7446 | effort 7: 10.9086 |
| gray photographs, 16 bits, linear | 9.0528 | | 9.1002 | effort 7: 9.2610 |

| what | samples | result | settles |
|---|---|---|---|
| the build, each frame alone | the eight sets | under JPEG XL on each: 0.25% under effort 9 on the nature film, 2.7% on the drama, 2.8% on HeLa's differences, 3.1% under effort 7 on HeLa's frames, 1.4% to 2.3% on the photographs | measured: the nature film, 0.30% over effort 9 before, is now under it |
| the build, the stream | the four sets of differences | 1.1% under effort 9 on the nature film | measured |
| each coder's model carried from the last frame that it coded, in the stream | the animation, HeLa's frames and differences, the nature film and the drama | 0.75%, 0.08% and 0.12% more bits on the first three, 0.03% and 0.06% fewer on the 1080p sets; each stream read back | refuted: a model that starts each frame fresh codes shorter on the small frames, and the 1080p frames take almost nothing |
| the bucket of 48 at half octaves, and of 48 or 72 at thirds of an octave | the animation, HeLa's frames 1 to 8, 8 differences of each 1080p film, and 3 photographs at 8 bits and at 16 bits, through select, each read back | 48 at half octaves: 0.08% fewer bits on the 16-bit photographs and the same bytes on every other set; thirds at 72: 0.11% fewer on the 16-bit photographs, 0.05% more on the animation, within 0.03% on the rest | refuted: past 2^16 the 32 buckets pool the 16-bit photographs' largest sums, and taking them apart gains 0.1% on that set alone |
| a fourth token model in the mix, of the far terms alone: the parent, the siblings and the lattice before | the same | 0.04% fewer bits on HeLa, 0.17% more on the animation, within 0.03% on the rest | refuted: the bucket's sum already carries the far terms |
| groups of G frames lifted in time as one lattice, G of 1 to 16, the tower with 9/7-M or 13/7 | HeLa's frames 1 to 32, the animation's frames | HeLa: 5.0292 bits a pixel at G 1, 5.0194 at G 2, 5.0578 to 5.0783 at G 4 to 16; the animation's frames: 2.8328 at G 1 and 1.8796 at G 4, against 0.5618 for its differences | refuted: a sensor's shot noise does not repeat from frame to frame, and the decoded video's repeated frames code shorter as differences |
| a least-squares predictor of 12 neighbors, its weights fitted to each whole frame after the fact, the residual coded by the plane path with no predictor | HeLa's frames 1 to 8, 8 differences of each 1080p film | 5.1480 bits a pixel on HeLa against the tower's 5.0234 on the same frames; 3.5641 and 3.9018 on the films' differences | refuted: one linear predictor for a whole frame is short of the tower on a sensor's frames and far short of it on decoded video |

## The frames against their differences

Each frame t of 1 to 32 codes two ways by select of the build of commit cbaa21f3a: the frame itself and its difference from frame t − 1. Each file reads back byte for byte. JPEG XL effort 9 codes the same frames as the harness runs it. The stream is bench_kcr's of commit e944c3ea7. It codes each frame as the frame or as its difference, the shorter, and it reads back byte for byte.

| frames 1 to 32, bits a pixel | the differences, each alone | the frames, each alone | the shorter, frame by frame | the stream of commit e944c3ea7 | JPEG XL effort 9, the frames | JPEG XL effort 9, the differences |
|---|---|---|---|---|---|---|
| the nature film | 2.2467 | 1.9721 | 1.9120, 31 frames | 1.8992, 31 frames | 1.9309 | 2.2524 |
| the drama | 4.1772 | 3.8236 | 3.8218, 31 frames | 3.8217, 31 frames | 3.9207 | 4.2913 |
| HeLa | 5.5169 | 5.0294 | 5.0294, 32 frames | 5.0292, 32 frames | 5.1522 | 5.6747 |
| the animation | 0.5618 | 2.2245 | 0.5618, 0 frames | 0.5540, 6 frames | 2.2627 | 0.5936 |

Each count is of the frames that went as frames. The rest went as differences.

| what | samples | result | settles |
|---|---|---|---|
| the frames against their differences | the four sets | the frames take 12.2% fewer bits on the nature film, 8.5% on the drama and 8.8% on HeLa; the differences take 75% fewer on the animation | measured: a difference holds two frames' noise, and only a scene that repeats codes shorter as one; the table's rows of differences measured the wrong form for the films |
| the stream that chooses the form frame by frame | the same | 14.7% fewer bits than the stream of differences on the nature film, 8.5% on the drama, 8.8% on HeLa and 1.4% on the animation | measured: bench_kcr's stream takes it |
| kcr against JPEG XL effort 9, each on the frames | the same | kcr's frames 2.1% over on the nature film, 2.5% under on the drama, 2.4% under on HeLa and 1.7% under on the animation; kcr's stream 1.6% under JPEG XL's frames on the nature film | measured: on the nature film's frames alone JPEG XL is ahead |
| a predictor of 12 neighbors by NLMS, as one more subpredictor of the weighted predictor, steps of 2^-3 to 2^-5 | the animation, HeLa's frames 1 to 8, 8 differences of each 1080p film, 3 photographs at 8 bits and at 16 bits | 0.16% to 0.25% fewer bits on the animation, 0.13% to 0.15% more on the 16-bit photographs, within 0.05% on the rest | refuted |
| JPEG XL's predictor with its maximum error as the bucket, in place of the residuals around the sample | the nature film's frames 1 to 8, each alone | 4.6% more bits on frame 1, 0.03% more on the rest | refuted: JPEG XL's first property alone does not take its lead |
| the second token model of the plane path by the predictor's maximum error, or by the gradient, with the west residual's sign, in place of the values' bucket and the prediction's sign | the nature film's frames 1 to 8, HeLa's frames 1 to 8, the animation's 32 frames, each alone | 0.05% fewer bits and 0.12% more on the nature film, the same bytes on HeLa, 0.09% more and 0.03% fewer on the animation | refuted: the mix already weighs the values' bucket down where it says nothing |

## Fluo-N2DL-HeLa in full

Both sequences of the Cell Tracking Challenge's training set Fluo-N2DL-HeLa, 92 frames each at 1100 × 700, 16 bits a sample, the largest sample 36863. The stream is bench_kcr's of commit e944c3ea7 by select, and it reads back byte for byte. JPEG XL effort 9 codes frames 1 to 91 of each, one file a frame, as the harness runs it, and each reads back. Each count is in bytes. kcr's count for frames 1 to 91 holds each frame's head of 5 bytes.

| bytes | raw, frames 1 to 91 | kcr, the whole stream | kcr, frames 1 to 91 | JPEG XL effort 9, frames 1 to 91 | kcr less JPEG XL |
|---|---|---|---|---|---|
| sequence 01 | 140,140,000 | 44,991,142 | 44,516,752 | 45,706,717 | −1,189,965 |
| sequence 02 | 140,140,000 | 49,315,803 | 48,821,006 | 49,452,820 | −631,814 |

| what | samples | result | settles |
|---|---|---|---|
| kcr against JPEG XL effort 9 on both sequences in full | 182 frames | 1,189,965 and 631,814 bytes fewer; the stream takes each of the 182 frames as a frame and none as a difference | measured |

## The exact counts of HeLa, C0

The program is the engine's exact_counts of commit a4a3c099c. It takes each bound as the bit length of n! / prod c_v! less 1, in exact integers. Each frame of 1 to 91 of each sequence is its own group for F1. Each subband of its tower, lifted by 9/7-M, is its own group for F2. Each group's counts cost C(n + K − 1, K − 1) more. K is the count of values from its least to its greatest.

The count for kcr is its stream of commit e944c3ea7 on the same frames, each frame's head of 5 bytes in. Each count is in bits.

| bits, frames 1 to 91 | F1 | F1 counts | F2 by subband | F2 counts | kcr |
|---|---|---|---|---|---|
| sequence 01 | 459,345,216 | 2,827,422 | 363,298,620 | 8,453,236 | 356,134,016 |
| sequence 02 | 550,060,404 | 3,163,018 | 405,036,101 | 9,625,962 | 390,568,048 |

| what | samples | result | settles |
|---|---|---|---|
| F1 and F2 in exact integers | the 182 frames, 70,070,000 pixels a sequence | F2 is 96,046,596 and 145,024,303 bits under F1 | measured: the first exact counts of C0; the tower takes that much as a coder that sees each subband with no order |
| kcr against F2 | the same | 7,164,604 and 14,468,053 bits under F2; 15,617,840 and 24,094,015 under F2 with its counts | measured: kcr's contexts take more than any coder of F2's class can |

## The photon transfer curve of HeLa as exact sums

The program is exact_counts transfer of commit 17349515f, on frames 0 to 91 of each sequence. Each pixel adds its difference d = b − a, between a frame and the frame before, to the sums of its level, a + b. Each pixel and its x neighbor add e = d − d_x to the sums of their level, the sum of their four samples (C5). Each level keeps its pairs, the sum and the sum of squares, each an exact integer. The table gives the totals over the levels.

| exact sums | levels | pairs | sum | sum of squares |
|---|---|---|---|---|
| sequence 01, d | 6,623 | 70,070,000 | 49,939,250 | 441,681,378,390 |
| sequence 01, e | 12,288 | 70,006,300 | −12,703 | 42,285,220,139 |
| sequence 02, d | 7,694 | 70,070,000 | 133,488,536 | 1,863,858,302,558 |
| sequence 02, e | 15,150 | 70,006,300 | −23,493 | 144,317,063,735 |

| what | samples | result | settles |
|---|---|---|---|
| the photon transfer curve as exact sums, a level each | 91 pairs of frames a sequence | 6,623 and 7,694 exact levels in time, 12,288 and 15,150 for the neighbors, with no level shared and no fraction | measured: step 2 of the order of work, the input of each category's functional |
| the neighbor's squares against the time's | the same | 10 times the sum of the squares of e is under the sum of the squares of d in each sequence, where noise alone gives e twice the squares of d | measured: most of what the frame differences hold is common to a pixel and its neighbor; the neighbor's difference removes it (C5) |
