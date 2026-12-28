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

## 2026-12-12

## The exact counts of HeLa, C0

The program is the engine's exact_counts, with F2 by level on the 5/3. It takes each bound as the bit length of n! / prod c_v! less 1, in exact integers.

Each frame of 1 to 91 of each sequence is its own group for F1. Each decomposition level of the engine's lifting transform, the 5/3, is its own group for F2, the root among them. Each group's counts cost C(n + K − 1, K − 1) more. K is the count of values from its least to its greatest. Each count is in bits.

| bits, frames 1 to 91 | F1 | F1 counts | F2 by level | F2 counts |
|---|---|---|---|---|
| sequence 01 | 459,345,216 | 2,827,422 | 374,892,321 | 5,413,938 |
| sequence 02 | 550,060,404 | 3,163,018 | 420,140,782 | 6,105,668 |

| what | samples | result | settles |
|---|---|---|---|
| F1 and F2 in exact integers | the 182 frames, 70,070,000 pixels a sequence | F2 is 84,452,895 and 129,919,622 bits under F1 | measured: the first exact counts of C0; the lifting transform takes that much as a coder that sees each level with no order |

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

## C0 of HeLa by pixel level

The program is exact_counts fifth, now named bylevel, on frames 1 to 91 of each sequence. A pixel's level is the exact sum of its samples over those frames, with no class of levels. The samples of all the pixels of one level make one group. C0 by pixel level is the sum of C0 over the groups, with each group's counts. The model is the levels of the pixels: one group over the pixels in raster order, paid once for the 91 frames (C2). Each count is in bits.

This is not F5. F5 is the code length under the category functionals, and the tree holds no functional (the table's order of work, step 3). The grouping by pixel level takes no functional.

| bits, frames 1 to 91 | levels | C0 by pixel level | its counts | model | model counts | F2 by level, the same frames |
|---|---|---|---|---|---|---|
| sequence 01 | 44,402 | 392,135,909 | 63,168,222 | 9,940,424 | 636,540 | 374,892,321 |
| sequence 02 | 66,020 | 456,526,478 | 146,661,134 | 11,467,681 | 561,636 | 420,140,782 |

| what | samples | result | settles |
|---|---|---|---|
| C0 with each pixel's level as the sum of its samples | the 182 frames | 17,243,588 and 36,385,696 bits over F2 by level, before its counts and the model | measured: a level of one pixel over time holds the fixed pattern and the shot level, and none of the structure of the cells that move; the lifting transform takes that structure, and C0 by this level does not |
| its counts against F2's | the same | 63,168,222 and 146,661,134 bits over 44,402 and 66,020 levels, against 5,413,938 and 6,105,668 over F2's levels | measured: each level states its own counts, and a group of few pixels pays for its span |

## The enumerative code of HeLa, by level

The program is exact_counts code of commit 69f4e3aa3, on frames 1 to 91 of each sequence. Each decomposition level of the 5/3 is one group. A group writes its least value and its span in 64 bits. Then it writes its counts as the rank of their stars and bars, and its arrangement as a rank (C0, C13). Each rank takes exactly the bits of its count.

The program decodes each frame from its bytes and lowers it against its samples. Each count is in bits, but the file's.

| frames 1 to 91 | ranks | counts | heads | file, bytes |
|---|---|---|---|---|
| sequence 01 | 374,892,321 | 5,413,938 | 69,888 | 47,547,058 |
| sequence 02 | 420,140,782 | 6,105,668 | 69,888 | 53,289,585 |

| what | samples | result | settles |
|---|---|---|---|
| the enumerative code by level | the 182 frames | the ranks take F2 by level to the bit, and the counts F2's counts to the bit; each frame reads back sample for sample | proved: the coder reaches C0's count exactly, with no rounding; a frame of 770,000 samples takes about 120 s |

## The row, column and plane sums of HeLa (C18)

The program is exact_counts transfer, on the 91 frame pairs of frames 0 to 91 of each sequence. Every pixel of a frame pair is a member, with no static set chosen. Thus the structure of the cells is in the sums. Each pair adds d squared, each row's sum of d squared, each column's and the plane's, as exact integers. A of a line is its squared sums less the squares. The pairs counts are K_row = 91 · 700 · 1100 · 1099, K_column = 91 · 1100 · 700 · 699 and K_plane less both.

| exact sums | A_row | A_column | A_plane − A_row − A_column |
|---|---|---|---|
| sequence 01 | 4,152,788,133,870 | 3,920,740,089,832 | 415,167,875,565,152 |
| sequence 02 | 17,989,877,253,840 | 16,424,768,309,012 | 966,163,564,719,514 |
| K | 77,006,930,000 | 48,978,930,000 | 53,827,844,070,000 |

| what | samples | result | settles |
|---|---|---|---|
| C18 over every pixel of each frame pair | the 182 frame pairs | each A is positive in each sequence | measured: the rows, the columns and the plane each share a part of the frame differences; with every pixel a member, the cells' structure is in each part |

## The fixed pattern and the quantization of HeLa

The program is exact_counts fixed, on frames 0 to 91 of each sequence. Each bit plane counts the pixels whose bit is the same in every frame: set in every frame, or clear in every frame (C10). The step is the greatest common divisor of each value present less the least.

| pixels of 770,000, set or clear in every frame | bit 5 | bit 6 | bit 7 | bit 8 | bit 9 | bit 10 | bit 11 | bits 12 to 14 | bit 15 |
|---|---|---|---|---|---|---|---|---|---|
| sequence 01 | 3 | 105,749 | 520,442 | 549,131 | 573,325 | 672,390 | 754,425 | 770,000 clear | 770,000 set |
| sequence 02 | 0 | 38,719 | 74,741 | 102,153 | 183,685 | 359,256 | 693,742 | 770,000 clear | 770,000 set |

| what | samples | result | settles |
|---|---|---|---|
| the bits that never flip | the 92 frames of each sequence | no pixel holds a bit 0 to 4 in every frame; bit 15 is set and bits 12 to 14 clear in every pixel | measured: the anchor bits lie from bit 5 up, and the 4 top bits are the same in every sample of both sequences |
| the step of the values | the same | values 32,995 to 36,863 and 32,978 to 36,863, 3,813 and 3,882 distinct, step 1 | measured: the quantization keeps every unit; no low bit is constant |

## The exact counts of the RSNA knee test series

The program is exact_counts dicom of commit b511c3776. It reads the 15 test series of the RSNA knee set from the competition's zip, through the tree's own zip, inflate and DICOM modules. Each slice is a frame of its own: F1 over its values, and F2 over the levels of its 5/3, each with its counts. A signed series takes its samples signed. Each count is in bits, but the raw bytes.

| series | slices | rows × columns | sign | raw bytes | F1 | F1 counts | F2 by level | F2 counts |
|---|---|---|---|---|---|---|---|---|
| the 15 test series | 557 | 512 × 512 to 960 × 960, one of 640 × 1280 | 5 unsigned, 10 signed | 599,191,552 | 2,302,011,930 | 13,523,243 | 1,355,020,260 | 27,961,679 |
| the series of 34 × 960 × 960 | 34 | 960 × 960 | unsigned | 62,668,800 | 307,818,817 | 1,016,479 | 185,984,315 | 3,200,817 |
| the series of 24 × 640 × 640 | 24 | 640 × 640 | signed | 19,660,800 | 110,588,596 | 1,543,964 | 84,194,940 | 2,573,729 |

| what | samples | result | settles |
|---|---|---|---|
| the raw bytes against the table | the 15 test series | 599,191,552, the table's row; the two single series are the table's 62,668,800 and 19,660,800 | measured: the zip and DICOM modules read the set the table measured |
| F2 by level with its counts against the stored set | the same | 1,382,981,939 bits, 172,872,743 bytes, 19,147,529 bytes under the 192,020,272 that the table gives the stored set | measured: F2 by level is a count, and no coder has run on the set. The count is 19,147,529 bytes under the stored files, which also hold their hash trees |

## The arithmetic code of HeLa, by level

The program is exact_counts arith of commit c9f415719, on frames 1 to 91 of each sequence. Each decomposition level of the 5/3 is one group, as in the enumerative code. A group writes its least value and its span as two words of 32 bits. Then it writes its counts as stars and bars, and its symbols, each drawn without replacement from the counts left (C0, C13). One range coder of 64 bits codes each frame's groups. The shares of a group multiply to its C0 number, and the coder loses under T units of 2^56 at a step of total T.

Each count is in bits, but the file's.

| frames 1 to 91 | C0 by level, counts and heads | code | sum S of the steps' totals | file, bytes | enumerative file, bytes |
|---|---|---|---|---|---|
| sequence 01 | 380,376,147 | 380,375,231 | 41,843,132,692,291 | 47,546,959 | 47,547,058 |
| sequence 02 | 426,316,338 | 426,315,393 | 41,853,877,638,005 | 53,289,476 | 53,289,585 |

| what | samples | result | settles |
|---|---|---|---|
| the arithmetic code by level | the 182 frames | 916 and 945 bits under the sum of C0's bits by group, which rounds each group up; the loss bound S / 2^55 is under 1 bit; each frame reads back sample for sample | measured: the code reaches C0's count of F2 by level within the bound, in 47 s and 49 s a sequence on the Pi, where the enumerative code takes about 120 s a frame |
| the coder against F5 | none | the counts are F2's, and the tree holds no functional | theory: the order of work, step 5, needs step 3's functionals |

## The arithmetic code of the RSNA knee test series

The program is exact_counts dicom of commit bb80b2cfd. It reads the 15 test series of the RSNA knee set from the competition's zip through the tree's own zip, inflate and DICOM modules. Each slice is a frame of its own, coded by level as HeLa's frames are, and each slice reads back sample for sample. The code holds the samples alone, with no DICOM header and no hash tree.

Each count is in bits, but the bytes.

| series | raw bytes | F2 by level, counts and heads | code bits | code bytes | the `.kcr` of the table, bytes |
|---|---|---|---|---|---|
| the 15 test series | 599,191,552 | 1,383,371,827 | 1,383,366,367 | 172,921,112 | 192,020,272, with hash trees and headers |
| the series of 34 × 960 × 960 | 62,668,800 | 189,208,996 | 189,208,745 | 23,651,110 | 25,218,496, sealed |
| the series of 24 × 640 × 640 | 19,660,800 | 86,785,565 | 86,785,312 | 10,848,176 | 11,319,416, sealed |

| what | samples | result | settles |
|---|---|---|---|
| the arithmetic code by level | the 557 slices | 5,460 bits under the sum of C0's bits by group; each slice reads back; 428 s on the Pi with the read of the zip | measured: the code reaches F2 by level on the knee set |
| the code against the stored set | the 15 test series | 172,921,112 bytes against 192,020,272, 19,099,160 under | measured; the stored files also hold their DICOM headers and their hash trees, and the code holds neither |

## The line of HeLa's transfer sums over every pixel

The program is exact_counts transfer of commit 14bcdd945, on the 91 frame pairs of frames 0 to 91 of each sequence. Each table's squares go through exact_types' least-squares line over their exact levels, each level weighted by its pairs. Noise of gain g and read variance R^2 gives the time table the slope g and the intercept 2 R^2. It gives the neighbor table g and 4 R^2.

Each slope and intercept is in thousandths, rounded toward 0. The exact numerators and denominators are in the program's output.

| thousandths | time slope | time intercept | neighbor slope | neighbor intercept |
|---|---|---|---|---|
| sequence 01 | 117,755 | −7,789,917,954 | 4,362 | −577,103,442 |
| sequence 02 | 116,124 | −7,684,826,104 | 3,356 | −443,697,279 |

| what | samples | result | settles |
|---|---|---|---|
| the transfer line over every pixel | the 182 frame pairs | slopes far past any gain, and intercepts far below 0 | refuted as the camera's line: every pixel is a member, the cells that move set the line, and the levels sit near 2^16 from an offset near 2^15. The camera's line needs the static voxels, which noise_detector takes and exact_counts does not |

## The line of HeLa's transfer sums over the static pixels

The program is exact_counts transfer of commit 681feab7f, on the same frames. It takes the noise detector's quiet static mask, now in C (noise_detector_static.c). The mask keeps the dimmest quarter of the pixels that change, never touch either end of the lane, and stay quiet. Their pairs alone go through the same line.

| frames 0 to 91 | static pixels | means up to | time slope, thousandths | neighbor slope, thousandths |
|---|---|---|---|---|
| sequence 01 | 194,586 | 33,066 | 50,066 | 3,037 |
| sequence 02 | 189,297 | 33,075 | 179,110 | 5,946 |

| what | samples | result | settles |
|---|---|---|---|
| the transfer line over the static pixels | the 182 frame pairs | slopes past any gain, and intercepts far below 0 | refuted as the camera's line: the values start near 32,995, and the static pixels' means reach only 33,066 and 33,075. One dark level holds them all, and no line through one level has a slope. HeLa holds no static pixels across the levels that a transfer line needs |

## kcr on the RSNA knee test series, against F2

The program is exact_counts dicom of commit 6273ec7c8, on the 15 test series. Each slice goes through the arithmetic code of F2's counts and through kcr's context coder. The context coder takes the same 5/3 coefficients with its model mixed, as bench_kcr runs it. Each slice decodes and reads back sample for sample through each coder. Neither code holds a DICOM header or a hash tree.

| series | raw bytes | arithmetic code of F2, bytes | kcr, bytes |
|---|---|---|---|
| the 15 test series | 599,191,552 | 172,921,112 | 152,320,620 |
| the series of 34 × 960 × 960 | 62,668,800 | 23,651,110 | 21,014,458 |
| the series of 24 × 640 × 640 | 19,660,800 | 10,848,176 | 10,251,321 |
| the series of 160 × 640 × 1280 | 262,144,000 | 40,517,901 | 33,708,537 |

| what | samples | result | settles |
|---|---|---|---|
| kcr against F2 | the 557 slices | 20,600,492 bytes under the code that reaches F2, smaller on each of the 15 series; 563 s on the Pi for both coders and the read of the zip | measured: kcr's contexts take what F2's memoryless levels cannot. F2 bounds no context coder, and F3 is the next bound to count |
| kcr against the stored set | the 15 test series | 152,320,620 bytes against 192,020,272, 39,699,652 under; against the sealed 25,218,496 and 11,319,416 of the two single series, 21,014,458 and 10,251,321 | measured; the stored files also hold their DICOM headers and their hash trees, and kcr's bytes hold neither |

## F3 in kcr's contexts on the RSNA knee test series

The program is exact_counts dicom of commit c1c766c74, on the 15 test series. A context is the class and the bucket of kcr's first token model, 1,280 of them. The walk of kcr_context_walk gives them, and kcr's own coder codes through the same walk. F3 sums each context's C0 bits and the bits of its counts. The sizes of the contexts and a head of 64 bits for each group add to it.

One arithmetic stream codes each slice to that count. The decode puts each value back by the walk, and each slice reads back sample for sample. A group's C0 plus its stars and bars is the length of Laplace's rule, an adaptive count that starts flat. The two ceilings move it by at max 1 bit. Thus this F3 bounds a coder that codes each value of a context as one symbol and learns its counts.

| series | raw bytes | arithmetic code of F2, bytes | arithmetic code of F3, bytes | kcr, bytes |
|---|---|---|---|---|
| the 15 test series | 599,191,552 | 172,921,112 | 160,153,314 | 152,320,620 |
| the series of 34 × 960 × 960 | 62,668,800 | 23,651,110 | 21,953,118 | 21,014,458 |
| the series of 24 × 640 × 640 | 19,660,800 | 10,848,176 | 10,761,707 | 10,251,321 |
| the series of 160 × 640 × 1280 | 262,144,000 | 40,517,901 | 35,042,714 | 33,708,537 |

| bits of the 15 series | F2 by level | F3 in kcr's contexts |
|---|---|---|
| the values' C0 | 1,355,020,260 | 1,172,691,566 |
| the counts, and for F3 the contexts' sizes | 27,961,679 | 96,460,665 |
| the heads | 389,888 | 12,249,856 |
| the code | 1,383,366,367 | 1,281,224,039 |

| what | samples | result | settles |
|---|---|---|---|
| F3 against F2 | the 557 slices | 12,767,798 bytes under the code of F2, smaller on each of the 15 series. C0 falls by 182,328,694 bits, and the counts and the heads rise by 80,358,954 | measured: kcr's contexts take bits that the levels alone do not take |
| kcr against F3 | the 557 slices | 7,832,694 bytes under the code of F3, smaller on each of the 15 series; 661 s on the Pi for the three codes and the read of the zip | refuted: the claim that F3 over whole values bounds no coder of kcr's kind. It is one measurement on 15 series, and no proof holds it. On these series kcr came in under the code of F3, and that says nothing of other data |

## 2026-12-14

## kcr's speed, its output the same bit for bit

Each change must make kcr faster and leave its output the same bit for bit. The bench, bench_kcr, runs on HeLa sequence 01, 92 frames of 1100 × 700, on the Pi. It encodes with the tower and its mixed model, then with the first model alone, and decodes each. The byte counts stay 45,650,810 and 45,833,677, and cmp finds each output equal to the one before. Each frame decodes back exactly.

A driver links the same sources with libc. Thus perf can see kcr's own functions. It lifts each frame with the tower, codes it with kcr_context_code, decodes it, and compares each value. It writes its bytes, and cmp compares them with the bytes of the commit before. It runs 20 frames of HeLa sequence 01, 10 frames of bp2 at 1920 × 1080 and 33 frames of at at 640 × 360. The decode times below are the driver's sums.

The driver broke a rule of orior. No program of orior links the C library, and a tool that measures obeys that rule too. The driver no longer exists. Its numbers below stay as the driver took them, and no program of orior took them again. The verdicts that rest on the driver alone rest on a tool outside the rule. The times of bench_kcr on 92 frames, and its byte counts, come from a program of the platform with no C library.

| what | samples | result | settles |
|---|---|---|---|
| each probability in 16, 16 and 8 bits, not 3 words of 32 (d5e900bcf) | HeLa, 92 frames | the mixed model encodes in 19.20 s against 20.14 s and decodes in 19.99 s against 20.82 s; the first model alone, 10.52 s against 10.81 s and 10.97 s against 11.37 s | measured, kept: each estimate stays from 1 to 65535, and the count stops at 128 |
| the mixer's four inputs in registers (08ce556fa) | HeLa, 92 frames | the mixed model encodes in 17.97 s against 19.20 s and decodes in 18.66 s against 19.99 s | measured, kept: the compiler stored the inputs as four words and read them back as one vector, and the core cannot forward that |
| each model's row of steps taken once a value, and the helpers of one decision inlined (c18b2094d) | HeLa, 92 frames; the driver on all three | the mixed model encodes in 15.84 s against 17.97 s and decodes in 16.37 s against 18.66 s; the first model alone, 9.17 s against 10.65 s and 9.40 s against 11.05 s | measured, kept: the full index of each table at each step took a fifth of the coder's instructions |
| the code of a value compiled once for each role (0fa3647d3) | HeLa, 92 frames; the driver on all three | the first model alone decodes in 9.01 s against 9.40 s; the mixed model stays at 15.89 s and 16.44 s | measured, kept: the range coder tested the role at each decision |
| the four together | HeLa, 92 frames | the mixed model encodes in 15.89 s against 20.14 s and decodes in 16.44 s against 20.82 s; the first model alone, 9.11 s against 10.81 s and 9.01 s against 11.37 s. The peak RSS is 14,848 KB to encode, against 15,360 KB, and 11,264 KB to decode, against 11,776 KB | measured |
| the bit length by the leading zero count | the driver, HeLa | 31,317,079,679 instructions against 31,322,766,734 | refuted: GCC already compiles kcr_bit_length's loop to one clz |
| each probability in 8 bytes, its count in 32 bits | the driver on all three | HeLa decodes in 1,620 ms against 1,663 ms with the first model alone, and in 3,096 ms against 3,161 ms mixed; the tables take a third more memory | refuted: the gain stays within the spread of one run to the next, for a third more memory |
| the estimate's step by a reciprocal: the gap's magnitude times ceil(2^32 / d), shifted down 32 | the driver on all three | the quotient equals C's quotient in each of the 16,515,198 cases, each gap from −65536 to 65536 and each divisor from 2 to 127. HeLa decodes in 1,854 ms against 1,663 ms with the first model alone, and in 3,449 ms against 3,161 ms mixed | refuted: exact, and slower. The branches of the step it replaces predict well, and the table read and the multiply come at each step |
| the estimate's step with no branch on the gap's sign: a mask from the coded bit | the driver on all three | HeLa decodes in 1,699 ms against 1,582 ms with the first model alone. The missed branches are 136,748,529 against 130,119,575 | refuted: the compiler had already made a select of that branch |
| the missed branches of the first model alone | the driver, HeLa | 130,119,575 for 30,800,000 values coded, an encode and a decode of each | measured: about 4 a value. The value's own bits are a little over 5, and the decoder's split and the unary code's end miss on them. No change of form takes those away |
| the guessed length code: it starts at the running mean of the lengths of the value's class and bucket, asks "equal?", then "longer?", then steps one length a decision | the driver on all three | mixed: HeLa 9,769,706 bytes against 9,786,540, decode 3,115 ms against 3,716 ms; bp2 5,605,780 against 5,610,468, 2,563 ms against 2,617 ms; at 2,655,961 against 2,654,282, 1,134 ms against 1,161 ms. First model alone: HeLa 9,816,010 against 9,827,906, 1,978 ms against 2,062 ms; bp2 5,638,086 against 5,638,988, 1,576 ms against 1,510 ms; at 2,696,733 against 2,689,182, 682 ms against 663 ms. The model grows by 998,080 bytes from 366,676 | measured: it changes the output, and it is not kept. It gains on HeLa, where most lengths are 2 to 4, and next to nothing on bp2 and at, where most are 0 or 1. Every model pays its tables at each reset |
| the walk's window: west, north-west, north and north-east carried along the row, not loaded at each value | HeLa, 92 frames; the driver on all three | the mixed model encodes in 15.65 s against 15.89 s and decodes in 16.02 s against 16.44 s; the first model alone, 8.76 s against 9.11 s and 8.75 s against 9.01 s. In three runs of the driver each, HeLa decodes in 1,520 to 1,548 ms against 1,580 to 1,593 ms with the first model alone, and in 3,090 to 3,100 ms against 3,150 to 3,153 ms mixed | measured, kept: the visit writes values[at], and the compiler cannot carry the neighbors across it |
| a bound: a copy that never divides in the estimate's step, its output different | the driver, HeLa | the first model alone decodes in 1,452 ms against 1,520 to 1,548 ms, and the mixed model in 2,991 ms against 3,090 to 3,100 ms | measured: the step's divides cost at most that much |
| the step's divide in 32 bits, not 64 | the driver on all three | HeLa decodes in 1,525 ms with the first model alone and in 3,110 ms mixed, against 1,520 to 1,548 ms and 3,090 to 3,100 ms | refuted: no gain past the spread of one run to the next |
| the mix of step k + 1 taken before the decision of step k, in the unary code | HeLa, 92 frames; the driver on all three | the mixed model encodes in 14.98 s against 15.65 s and decodes in 14.93 s against 16.02 s; the first model alone, 8.59 s against 8.76 s and 8.53 s against 8.75 s. In three runs of the driver each, HeLa decodes in 2,846 to 2,849 ms mixed against 3,090 to 3,100 ms, and in 1,478 to 1,481 ms against 1,520 to 1,548 ms with the first model alone | measured, kept: step k + 1 reads rows and weights that the update of step k leaves alone. A missed prediction of the decision then waits on the range alone, not on the whole mix again |
| the chance of step k + 1 taken before the decision of step k, with the first model alone | the driver on all three | HeLa decodes in 1,503 to 1,505 ms against 1,478 ms; bp2 in 1,156 ms against 1,133 ms | refuted: one model's chance is a read and a clamp, a short chain, and the extra read at each value costs more than it saves |
| the clamps of kcr_one_4096 and kcr_squash taken out, since their inputs stay inside them | the driver on all three | 41,639,335,574 instructions mixed on HeLa against 41,639,335,787, and the same times | refuted: the compiler had already proved them dead and taken them out |
| a short path for a probability whose count is at its cap: one test, then both shifts | HeLa, 92 frames; the driver on all three | the mixed model encodes in 14.26 s against 14.98 s and decodes in 14.31 s against 14.93 s; the first model alone, 8.21 s against 8.59 s and 8.44 s against 8.53 s. The driver's HeLa decodes in 2,718 to 2,721 ms mixed against 2,845 ms, with 38,238,660,615 instructions against 41,639,335,787 | measured, kept: the general path tested the count three times at each update, and a hot context reaches the cap soon |
| the walk in two passes over chunks of 256: the sums of the neighbors from rows coded before, then the two west terms at each value | the driver on all three | HeLa decodes in 1,497 ms against 1,460 ms with the first model alone, and in 2,759 ms against 2,720 ms mixed; bp2 and at slower too | refuted: the stores and loads through the chunk's arrays cost more than the chain they take the sums off |
| the tower's frames on 1 to 4 threads: `kcr frames` in bench_kcr. Each worker is a job on a ticket ring of embedded_types, as the command line starts its jobs. A worker takes its next frame by one atomic add, and no thread takes a lock | HeLa, 92 frames | mixed, on 1, 2, 3 and 4 threads: encode 14,132, 7,177, 4,870 and 3,685 ms; decode 14,169, 7,167, 4,855 and 3,679 ms. The first model alone: encode 8,122, 4,175, 2,908 and 2,146 ms; decode 8,276, 4,229, 2,860 and 2,179 ms. Each frame equals the bytes of senc's stream and the samples of the input. The peak RSS is 8,704, 17,920, 26,624 and 35,328 KB, against 14,848 KB for senc and 11,264 KB for sdec | measured: a tower frame resets its model and reads no other frame. Thus the frames code apart, and the output stays the same bit for bit. Each thread holds the cells of one frame, about 8,700 KB |
| kcr's output at the seven kept commits, by bench_kcr alone. The commits are d5e900bcf, 08ce556fa, c18b2094d, 0fa3647d3, 54b09e48e, a2aacd5cd and 26aefaf99, each against the commit before d5e900bcf. Each builds in its own worktree | bp2 and at, 33 frames each; HeLa, 92 frames | each stream equals the base's, byte for byte, at both levels. Mixed, then the first model alone: bp2 18,903,491 and 19,000,538 bytes; at 2,654,459 and 2,689,356 bytes. HeLa, at the base and at 26aefaf99: 45,650,810 and 45,833,677 bytes | measured: the same bit for bit at each commit. A program with no C library now holds the claim on bp2 and at. Before, the driver alone checked it |

## Where kcr's bytes go, and the coder check of its even bits (arto, R6)

A scratch copy of kcr_range.c codes each part of a value into a range stream of its own at the coder's own odds. It builds like bench_kcr, with no C library. The parts are the bit length in unary, the two modeled mantissa bits, the mantissa bits at even odds, and the sign. The stream itself stays the same: cmp finds it equal to bench_kcr's, byte for byte, on each set. 

The same copy codes the even bits again under five models, the coder check of the noise floor (build plan, R6). Three take kcr's adaptive probability, in context: the depth under the leading one with the bit length, then the bucket too, then the bit above. Two take the frame's exact counts, (2 n0 + 1) / (2 n + 2): by length and depth, then by depth alone. Every model resets with each frame, as kcr's own do. The tower codes each set, mixed.

| what | samples | result | settles |
|---|---|---|---|
| the parts of the stream | HeLa, 92 frames: 45,650,810 bytes | length 20,421,281, mantissa 12,736,358, even bits 4,507,391, sign 7,984,733 bytes | measured: the even bits hold 4,507,391 bytes of 45,650,810 |
| the parts of the stream | bp2, 33 frames: 18,903,491 bytes | length 11,408,755, mantissa 3,052,848, even bits 855,604, sign 3,585,929 bytes | measured |
| the parts of the stream | at, 33 frames: 2,654,459 bytes | length 1,406,714, mantissa 534,039, even bits 290,198, sign 423,183 bytes | measured |
| the even bits under kcr's adaptive probability: by depth, by bucket, by the bit above | HeLa; bp2; at | HeLa 4,519,648, 4,548,207 and 4,525,916 bytes against 4,507,391. bp2 858,632, 865,079 and 859,828 against 855,604. at 293,382, 299,598 and 294,477 against 290,198 | measured: each adaptive model costs bytes on these bits |
| the even bits under the frame's exact counts: by length and depth, by depth alone | HeLa; bp2; at | HeLa 4,478,211 and 4,479,582 bytes against 4,507,391. bp2 850,800 and 850,891 against 855,604. at 289,605 and 289,538 against 290,198 | refuted: the even bits as irreducible noise. A coder shortens them on all three sets, by 29,180, 4,804 and 660 bytes. At depth 2 under the leading one HeLa holds 11,462,631 ones in 25,531,119 bits, bp2 2,033,905 in 4,526,630, and at 577,079 in 1,244,536. A magnitude of noise is likelier small than large, and its bits below the lead lean to zero |

The even bits are no cut for the `.knf`. They hold 4,507,391 bytes of HeLa's 45,650,810, and the table's F4 for HeLa puts most of the stream at the floor. The cut of R6 thus runs through the whole value: its length, its mantissa and its sign at the voxel's level on the transfer line.

The even bits then go into kcr's own stream under the frame's counts, by length and depth, in place of even odds. A scratch copy of kcr_range.c does it, and bench_kcr times it against kcr on HeLa's 92 frames, two rounds each. Each decode equals the input.

The exact division of orior's integers (`orior_exact_divide_exact`, by the 2-adic inverse of the odd part) gives a quotient only where the remainder is zero. The odds (2 n0 + 1) / (2 n + 2) seldom divide evenly. The second copy thus takes no divide at all. It halves both counts at 4,096 and reads 2^47 / (n + 1) from a table: one product and a shift.

| what | samples | result | settles |
|---|---|---|---|
| the even bits by the frame's counts, a divide for each bit | HeLa, 92 frames | 45,621,464 bytes against 45,650,810. Encode 14.42 s in both rounds against 14.09 and 14.13 s; decode 14.68 and 14.69 s against 14.19 and 14.22 s | measured: 29,346 bytes fewer and slower each way |
| the even bits by counts halved at 4,096, the odds by a table of reciprocals, no divide | HeLa, 92 frames | 45,617,322 bytes. Encode 14.43 s in both rounds against 14.09 and 14.11 s; decode 14.70 and 14.69 s against 14.21 and 14.20 s | measured: 33,488 bytes fewer, and the same time as the divide |
| the decodes under perf stat | HeLa, 92 frames | kcr 33,912,930,744 cycles, 91,798,707,284 instructions, 270,971,086 branch misses. The divide 34,966,737,252, 94,557,487,892 and 291,964,438. The table 35,088,749,694, 94,791,571,984 and 287,726,046 | refuted: the divide as the cost. The model of the even bits costs about 2,760,000,000 instructions and 21,000,000 branch misses. With no model their odds are a constant, and the coder's product reduces to a shift |

## The noise floor of HeLa in exact integers (arto, R6)

A scratch program, ptl, reads HeLa sequence 01 two frames at a time, with no C library. Take a voxel v, its x neighbor w and frames t and t + 1. It forms d = x[t+1][v] - x[t][v], d_x the same at w, and dd = d - d_x (C5). The bin is the sum of the four samples less 128,000, in steps of 64. Each bin keeps the exact sums of dd, dd^2, d d_x, d^2 and d_x^2, and the exact median of |dd| (C6, C8).

ptl also codes each dd as kcr binarizes a value: its bit length in unary, each bit under the leading one, and the sign. Each decision takes the exact counts of its bin and its place. The range coder counts the bytes it would write.

For white Gaussian noise of variance σ², dd holds four draws and has variance 4σ². The double difference is then the noise doubled, and its code takes one bit a voxel more than the noise. Structure left in dd only adds bits. Thus 8 times the bytes of dd, less one bit a voxel, bounds the floor from above.

| what | samples | result | settles |
|---|---|---|---|
| the sums by level | HeLa, 91 pairs of frames, 70,006,300 voxels | 63,501,695 voxels sit in the six background bins 63 to 68. There Σdd² / n runs from 2,058,435 / 18,306 to 3,971,081,197 / 27,236,437 and climbs with the level, and the median of |dd| is 7 to 9. Over the cells it climbs further, and the median reaches 82 by bin 184. In bin 66 Σ d d_x is 3,169,486,678 against Σ d^2 of 4,984,652,225 | measured: the frame difference carries a part common to neighbors, which dd takes out (C5, C6). In the background the noise grows with the level. The quiet static pixels hold one dark level only (above), and these bins read no line of the camera (C7) |
| dd coded by the exact counts of its bin | the same | 50,758,071 bytes. 8 times that, less 70,006,300, is 336,058,268 bits | measured |
| the floor against kcr | HeLa, 92 frames, 70,840,000 voxels | the bound at kcr's voxels: 336,058,268 x 70,840,000 / 70,006,300 bits, which is 42,507,545 bytes. kcr takes 45,650,810 | measured, an upper bound: kcr sits at least 3,143,265 bytes above the floor of these frames. The floor holds at most 42,507,545 of kcr's bytes, and nearly all of it is the background's |

## The shared terms of the camera cut out of HeLa (arto, R6; rows 8, 9 and 10)

A scratch program, cut, with no C library, takes the noise detector's quiet static mask: 194,586 pixels, means up to 33,066. A static pixel's departure in frame f is F x_f(v) less its total over the F frames, an exact integer. The plane term of a frame is that departure's mean over the static pixels, rounded to an integer. Each row's term is the mean of the rest over its static pixels, and then each column's. Every pixel of the frame loses its plane, row and column terms.

The terms go through a range coder by the exact counts of their kind. kcr codes the frames that remain. Its decode equals the cut frames in each run. No program yet adds the terms back to check the cut itself.

| what | samples | result | settles |
|---|---|---|---|
| plane, row and column terms together | HeLa, 92 frames | 92 plane terms, 28 nonzero; 64,400 row terms, 47,366 nonzero; 101,200 column terms, 69,485 nonzero. The terms take 56,197 bytes, and kcr 45,724,361 on the frames left: 45,780,558 against 45,650,810 | refuted: the split costs 129,748 bytes |
| the plane term alone | the same | 46 bytes of terms, and kcr 45,650,810 | refuted: kcr takes the same bytes for a frame less a constant |
| the row terms alone | the same | 23,999 bytes of terms, 47,147 of them nonzero, and kcr 45,661,643 | refuted: 34,832 bytes over |
| the column terms alone | the same | 32,919 bytes of terms, 67,960 of them nonzero, and kcr 45,713,329 | refuted: 95,438 bytes over |

The same program then takes a fixed image out of every frame before its terms, paid once (C2). For DSNU (row 18) a static pixel loses its rounded mean over the frames less the static pixels' rounded mean, and other pixels lose nothing. For the mean image every pixel loses its rounded mean over the frames. kcr prices the image as one frame. Each decode equals what kcr coded.

| what | samples | result | settles |
|---|---|---|---|
| the static pixels' fixed pattern (DSNU), no terms | HeLa, 92 frames | kcr 45,787,049 bytes on the frames and 88,423 on the image: 45,875,472 against 45,650,810 | refuted: 224,662 bytes over. A static mean over 92 frames still holds a share of the noise |
| each pixel's mean image, no terms | the same | kcr 45,784,916 bytes on the frames and 238,748 on the image: 46,023,664 | refuted: 372,854 bytes over. The mean holds the cells that move, and each frame takes it out where they are not |

## 2026-12-15

## The camera cut on nine sets beyond microscopy (arto, R6 and R8)

The sets come from public sources with their SHA-256 sums (`compress_bench/corpus/fetch_corpus.sh`). The CCD set is Zenodo 3245296 (CC BY 4.0): bias, dark, flat and light frames of one thermoelectric camera. Raw HST ACS, JWST NIRCam, Keck LRIS and SDSS frames come from AstroCompress (MIT). The CT set is Zenodo 18225140 (CC0), one series of 107 slices. Each set is one stack of 16-bit lanes, the files in turn.

| set | lanes | raw bytes | kcr bytes | encode | decode |
|---|---|---|---|---|---|
| ccd_bias | 4109 x 4096 x 10 | 336,609,280 | 110,096,395 | 35.36 s | 35.28 s |
| ccd_dark | 4109 x 4096 x 10 | 336,609,280 | 113,426,247 | 36.84 s | 36.00 s |
| ccd_flat | 4109 x 4096 x 10 | 336,609,280 | 206,914,467 | 57.83 s | 58.04 s |
| ccd_light | 4109 x 4096 x 2 | 67,321,856 | 25,388,274 | 7.82 s | 7.85 s |
| hst_acs | 4144 x 2068 x 8 | 137,116,672 | 47,152,752 | 14.57 s | 14.65 s |
| jwst_nircam | 2048 x 2048 x 12 | 100,663,296 | 70,951,554 | 24.84 s | 24.86 s |
| keck_lris | 2248 x 2048 x 4 | 36,831,232 | 19,183,025 | 5.48 s | 5.50 s |
| sdss_cube | 800 x 800 x 10 | 12,800,000 | 3,810,967 | 1.24 s | 1.22 s |
| ct_torso | 512 x 512 x 107 | 56,098,816 | 15,845,001 | 5.43 s | 5.44 s |

Every decode equals its stack. The cut runs as on HeLa, with two changes. A pixel that leaves the lane wraps modulo 65,536, and the program counts the wraps. The program then adds the terms and the image back to the frames that kcr codes, and every pixel must come back. Each run below passes that check.

| what | samples | result | settles |
|---|---|---|---|
| plane, row and column terms | the nine sets | Over kcr's baseline by 82,773 (ccd_bias), 70,219 (ccd_dark), 24,807 (ccd_flat), 56,775 (ccd_light), 69,366 (hst_acs), 30,117 (jwst_nircam), 90,854 (keck_lris), 4,877 (sdss_cube) and 250,574 (ct_torso) bytes | refuted on every set |
| the static pixels' fixed pattern (DSNU) | the same | Over by 3,704,104 (ccd_bias), 3,879,318 (ccd_dark), 55,568, 79,118, 27,257, 479,964, 162,116, 103,189 and 16,805 bytes, in the same order | refuted on every set |
| each pixel's mean image | the same | Over by 5,871,213 (ccd_bias), 4,181,095 (ccd_dark), 11,444,606 (ccd_flat), 9,674,799 (ccd_light), 20,110,402 (hst_acs), 2,851,566 (keck_lris) and 204,946 (sdss_cube) bytes. Under by 24,233,594 on jwst_nircam (46,717,960 against 70,951,554) and by 857,863 on ct_torso (14,987,138 against 15,845,001) | refuted on seven sets; open on two |

The JWST set is an uncalibrated ramp: 2 integrations of 6 groups each, every group a read of the same pixels. Each pixel keeps its reset level through the ramp. The CT slices keep the outline of one body. In both sets one image holds in every frame, and kcr's frames do not take it. A coder that takes it is shorter. The mean image is thus structure (C6).

The open question is the predictor: a prediction from the frame before may take the same bytes without an image paid once.

## FITS read and written back by the engine (R8)

The engine reads FITS now (`includes/formats/fits`, FITS Standard 4.0), and its bridge writes each file back. The side bytes hold the file less its image, its other units whole. The program arto encodes each file and decodes it. Then `cmp` compares the decode with the file.

| file | bytes | arto bytes | encode | decode | settles |
|---|---|---|---|---|---|
| ccd Bias C001 | 33,670,080 | 11,249,942 | 7,779 ms | 3,977 ms | byte for byte |
| ccd AutoFlat 001 | 33,670,080 | 21,259,108 | 12,655 ms | 6,405 ms | byte for byte |
| HST j6la01umq, unit 1 | 34,344,000 | 18,176,833 | 10,831 ms | 2,849 ms | byte for byte. The side bytes hold the other units |
| JWST nrca1 uncal | 100,716,480 | 45,518,352 | 34,854 ms | 17,304 ms | byte for byte |
| Keck LR.20051204.41155 | 9,221,760 | 4,909,520 | 3,005 ms | 1,525 ms | byte for byte |
| SDSS cube | 12,810,240 | 4,182,077 | 2,985 ms | 1,541 ms | byte for byte |

All 21 files of the corpus come back byte for byte, the rows above among them. `fits_read_check` passed 74 checks at this point, and 242 after the tile-compressed images and the unit forms below.

## Lossless JPEG decoded at the speed of libjpeg-turbo (R8)

The decoder (`includes/codecs/ljpeg`) reads ITU-T T.81 process 14. The test stream comes from a GE DX image of GDCM's test data. It holds 1410 by 1480 samples of 14 bits. libjpeg-turbo 3.2.1 encoded it under predictor 1, and the stream holds 2,000,071 bytes. Each row times one decode in a loop of 20 on the Pi 5. Every version writes the same 4,173,600 bytes.

| decoder | one decode |
|---|---|
| one bit at a time, F.16 over each code length | 71 ms |
| a 64-bit bit buffer, a 9-bit lookahead of code and category, loops by line | 34 ms |
| the lookahead also holds the difference where the code and its extra bits fit in 9 bits, and 8 bytes refill at once where none is 0xFF | 27.5 ms |
| the bit state and the output in locals of the scan, out of reach of the sample stores | 22.5 ms |
| libjpeg-turbo 3.2.1, `tjbench -pixelformat gray` | 23.0 ms |

The last step came from the profile. A store through `unsigned char *` may alias any object, and the bit state sat in the walk on the stack. Thus each sample store forced a reload of the buffer and the walk's fields. Before the step, two of those reloads were the hottest instructions of the profile after the lookahead load.

The streams of others decode as their own decoders do: 114 frames of the pydicom and GDCM test files as GDCM, and 113 as DCMTK. 112 DCMTK encodings over predictors 1 to 7 decode as both. 336 libjpeg-turbo encodings with restart intervals decode as `djpeg`. 10 DNG raw images, 1,435 tiles, decode as LibRaw. The tallies stay the same at each step of the table.

## TIFF and DNG files written back from their crystals (R8)

The TIFF reader keeps the file less its strips and tiles as side bytes, with a part for each chunk. The part holds the chunk's samples outside the image and the bytes that its samples do not give. For a lossless JPEG chunk those bytes are the recipe of its stream. The bridge codes each chunk again from the array and its part. The reader now also reads lossless JPEG chunks, packed samples of 9 to 15 bits, and DNG raw images in SubIFDs.

| files | read | back byte for byte | differ | bytes of files | bytes of crystals |
|---|---|---|---|---|---|
| raw.pixls.us DNGs | 40 of 45 | 40 | 0 | 869,018,207 | 474,305,296 |
| libtiff and GDAL test TIFFs | 138 of 444 | 114 | 0 | | |

Of the 45 DNGs, 3 hold RGB samples and 2 are JPEG files under a DNG name. The 24 TIFFs that read but have no bridge hold LZW (12), Deflate (7), zstd (3) or PackBits (2) chunks. Their crystals keep no side bytes, as before. Each array matches an independent decode: all 40 DNGs agree with LibRaw's `raw_image` once each file's LinearizationTable maps the stored samples (4 files). The 139 TIFFs the reader takes agree with GDAL's decode.

One XIAOYI YI 4K file, a DNG 1.0 of lossless JPEG tiles, gives a crystal of 8,091,507 bytes from a file of 8,035,462. The Google Pixel 4 XL gives 11,001,546 from 11,402,436. Where the file already holds lossless JPEG, the crystal gains little over it.

## The parent's container moved out of the crystal into its construction set (R8)

Until this step the crystal kept the parent's side bytes and the members' tables, after a deflate pass over the side bytes. The side bytes are the file less its samples. The deflate pass came in with the first import, and the TIFF bridge put its container data there too. That placement was wrong. A crystal holds information at its complexity. What rebuilds the parent around it is its construction set, `.kcs` ([gnascor.md](https://github.com/dstroy0/verto/blob/main/src/cu/transpiler/gnascor.md)).

The deflate pass was the wrong tool as well. The embedded previews are JPEG files and do not shrink. The recipes of lossless JPEG chunks shrink because they are redundant. That asks for a coder of their structure and not for a generic LZ pass.

The side bytes of the 40 DNGs that read, measured before the move. The parts are the chunks' samples outside the image and the bytes their samples do not give.

| chunks | files | bytes of files | side bytes | of which parts | deflated |
|---|---|---|---|---|---|
| uncompressed | 30 | 766,788,532 | 13,784,907 | 158,893 | 10,823,735 |
| lossless JPEG | 10 | 102,229,675 | 11,216,395 | 9,176,449 | 1,827,561 |

For an uncompressed DNG the side bytes are the file's other content: previews, EXIF and maker notes. They run from 459 bytes (FIMI X8SE) to 2,774,614 after deflate (Lumia 950 XL). For a lossless JPEG DNG the parts are most of them. The Panasonic DMC-LX1 has 2,150,642 bytes of recipes in 2,271,114 side bytes, and deflate takes the whole to 119,956.

Now the crystal holds the samples, its seal and the count of the parent's members. The construction set lies beside it, `<name>.kcs` for `<name>.kcr`. It holds the members' tables, their names, and the side bytes as the reader kept them, with no deflate pass. The seal's side root is over those bytes and its members root over the tables, and the sample root seals both roots. A construction set thus verifies against its crystal, and the crystal's samples verify without one. A crystal with no members has no construction set.

The HTC 10 DNG gives a crystal of 10,865,392 bytes and a construction set of 48,334 bytes, and comes back byte for byte. `arto -t` refuses the pair in five states. Its construction set is absent, or one byte short, or another crystal's. One side byte differs, or one word of a member table does. `arto -d` writes nothing in each case. An ingest over an old pair takes the old set away.

`tiff_bridge_check` (128), `tiff_subfile_check` (11), `dicom_write_check` (50), `fits_read_check` (74), `ljpeg_check` (67) and the seal's own test (1,008 cases) pass. The four corpora ran again on the pair. No verdict changed, and no file differs.

| corpus | files | same | refused | unbridged |
|---|---|---|---|---|
| DNG | 45 | 40 | 5 | 0 |
| TIFF | 444 | 114 | 305 | 24 |
| DICOM | 30 | 28 | 2 | 0 |
| FITS | 110 | 54 | 56 | 0 |

The FITS refusals at this point were files the reader did not take. They carried 32-bit and 64-bit floats, 32-bit integers, scaled 16-bit images, or tile-compressed tables. The rest were files of tables with no image. The section on every unit of a FITS file, below, takes them all. arto says "not compressed" for each failed ingest, whatever the cause. The side bytes still go into the construction set as the reader kept them: the measurement above, less its deflate column. A coder for the recipes and one for the embedded JPEG previews are the open work.

## The whole file as one lattice (R8)

The question was what happens when the whole file, container and all, goes through the tower and the context coder. A scratch driver put each file in a lattice of 2,880 lanes a row for FITS and 4,096 for the DNG. It coded two forms of each: one lane a byte, and one lane a big-endian 16-bit word.

| file | source | crystal and set | one lane a byte | one lane a word | xz -9 |
|---|---|---|---|---|---|
| NICMOS mosaic FITS, 32-bit floats | 1,198,080 | 1,071,224 | 776,983 | 832,143 | 473,804 |
| WFPC2 FITS, refused | 699,840 | none | 696,780 | 699,605 | 584,272 |
| Autel 16-bit DNG | 24,130,901 | 12,203,636 | 23,202,716 | 24,498,115 | 10,613,100 |
| JWST NIRCam uncal FITS | 100,716,480 | 45,561,862 | 95,658,593 | 73,528,838 | 78,718,348 |

The container bytes do not lift. Headers, tag tables and float words have no neighbor that a 5/3 lift predicts, and the coder spends about a byte on each. The samples lose their lattice, because a file row is not an image row. On the DNG the byte form costs 1.9 times the crystal. The JWST word form beats xz only because 99.9 percent of that file is 16-bit samples on 2,880-byte rows. It still costs 1.6 times the crystal.

Where the crystal loses, as on the NICMOS floats, xz wins with a model of IEEE floats, which the tower lacks. The container goes to the construction set and the samples go to the tower. A float coder is the open work. The driver, on the JWST file, took 679 MB: four bytes a lane for the whole file beside the coder's two.

## Every unit of a FITS file read and written back (R8)

The reader took an image unit alone. With every BITPIX read, the 110 FITS files of the corpus gave 70 the same and 40 refused. The refusals: 9 images in tiles, 19 tables, 3 random groups, 8 units of no data, and 1 file that is not FITS. The work below takes every legal unit. Only the file that is not FITS stays refused.

A tile-compressed image (FITS Standard 4.0, Sect. 10.1) is a binary table, a row a tile, the tile's stream in the heap. Three coders now write the streams as cfitsio writes them: Rice at BYTEPIX 1, 2 and 4 with any BLOCKSIZE, PLIO, and H-compress at scale 0 (`includes/codecs/rice`, `plio`, `hcompress`). The read decodes each tile into the lattice, codes it again, and compares. A tile that comes back byte for byte is a hole in the side bytes, and the bridge codes it again from the lattice. A tile of raw words, NOCOMPRESS or the UNCOMPRESSED_DATA column, is a hole too.

Every other tile stays in the side bytes whole. A gzip tile stays until deflate replays. A quantized H-compress tile stays because its pixels do not give its coefficients back.

Every other unit has a lattice too. Random groups (Sect. 6) read as a row per group, its parameters then its elements. A table, or any other unit of data, reads as its rows of bytes, and its heap stays in the side bytes. A unit of no data reads as its header, rows of 80 bytes.

The reader takes the first image unit, else the first unit of data, else the first header. Bytes after the last unit that form no unit are special records (Sect. 3.5), and the side bytes keep them.

| step | same | differs | refused | time |
|---|---|---|---|---|
| every BITPIX, image units alone | 70 | 0 | 40 | 566.88 s |
| tile-compressed images added | 79 | 0 | 31 | 568.86 s |
| every unit a lattice | 109 | 0 | 1 | 568.51 s |
| raw tiles coded again, the final reader | 109 | 0 | 1 | 567.68 s |

The nine tile-compressed files of the corpus, astropy's test data, each come back byte for byte. The table gives the file, the crystal and construction set together, and what the tiles are.

| file | bytes | crystal and set | tiles |
|---|---|---|---|
| m13, no tiles | 184,320 | 56,050 | none: BITPIX 16 image |
| m13_rice | 69,120 | 64,400 | Rice, coded again |
| m13_hcomp | 69,120 | 62,708 | H-compress, coded again |
| m13_plio | 178,560 | 64,979 | PLIO, coded again |
| m13_gzip | 123,840 | 175,875 | gzip, kept whole |
| comp | 86,400 | 87,184 | Rice, coded again |
| compressed_image | 8,640 | 9,478 | Rice, coded again |
| compressed_float_bzero | 8,640 | 9,227 | Rice, coded again |
| double_ext | 11,520 | 12,216 | Rice, coded again |
| compressed_with_nan | 11,520 | 14,108 | Rice, coded again |

The m13 image in Rice tiles costs 64,400 bytes against 56,050 for the plain image. The tower codes the same pixels, and the construction set adds the table and headers. The gzip file costs more than itself, since its tiles stay whole in the set and the lattice holds the pixels a second time.

The corpus has few tile files. `deps/base/utils/test/includes/formats/fits/fits_tiled_made.py` writes 26 more with astropy 7.0.1, which carries cfitsio's own tile code. They cover Rice at every BYTEPIX and at BLOCKSIZE 16, tiles across rows and over a cube, GZIP_1 and GZIP_2, and lossless gzip of floats. They cover PLIO masks, H-compress lossless and quantized with and without smoothing, quantized and dithered floats with and without NaN, and NOCOMPRESS. All 26 come back byte for byte. The construction set against the file less its heap says which tiles the bridge codes again.

| file | bytes | heap | set | crystal | tiles |
|---|---|---|---|---|---|
| rice_i16_rows | 17,280 | 10,057 | 7,450 | 12,136 | coded again |
| rice_i16_tiles, 16 by 32 | 17,280 | 10,638 | 6,808 | 12,136 | coded again |
| rice_u16, BZERO 32768 | 17,280 | 10,009 | 7,404 | 12,160 | coded again |
| rice_u8_bytepix1 | 8,640 | 1,537 | 7,333 | 4,012 | coded again |
| rice_i32 | 34,560 | 25,914 | 8,781 | 57,288 | coded again |
| rice_block16 | 17,280 | 10,020 | 7,396 | 12,136 | coded again |
| rice_cube, 3 planes | 34,560 | 28,462 | 6,239 | 32,976 | coded again |
| rice_f32_quant | 23,040 | 11,980 | 11,288 | 27,876 | coded again |
| rice_f32_dither | 25,920 | 11,981 | 14,168 | 28,480 | coded again |
| rice_f32_nan | 25,920 | 13,160 | 12,986 | 28,100 | coded again |
| rice_f64_quant | 17,280 | 9,998 | 7,418 | 30,220 | coded again |
| plio_u8 | 11,520 | 3,528 | 8,213 | 4,012 | coded again |
| plio_i16_mask | 8,640 | 892 | 7,883 | 4,472 | coded again |
| hcomp_i16_lossless | 17,280 | 10,159 | 7,257 | 12,136 | coded again |
| hcomp_i16_rows | 17,280 | 10,559 | 6,856 | 12,136 | coded again |
| hcomp_i32 | 34,560 | 27,035 | 7,655 | 57,288 | coded again |
| hcomp_u8 | 8,640 | 941 | 7,827 | 4,012 | coded again |
| hcomp_f32_quant | 20,160 | 11,705 | 8,588 | 27,184 | coded again |
| hcomp_scaled, scale 3 | 17,280 | 9,350 | 17,413 | 12,120 | kept whole |
| hcomp_scaled_nosmooth, scale 2 | 17,280 | 9,812 | 17,420 | 12,152 | kept whole |
| nocompress_i16 | 34,560 | 25,414 | 9,374 | 12,136 | raw words, coded again |
| gzip1_i16 | 31,680 | 23,642 | 31,903 | 12,136 | kept whole |
| gzip2_i16 | 20,160 | 14,003 | 20,291 | 12,136 | kept whole |
| gzip2_i32 | 40,320 | 33,387 | 40,543 | 57,288 | kept whole |
| gzip1_f32_lossless | 57,600 | 49,613 | 57,832 | 57,980 | kept whole |
| gzip2_f64_lossless | 97,920 | 89,153 | 98,152 | 117,380 | kept whole |

Every Rice, PLIO, lossless H-compress and raw tile comes back from the lattice, the quantized floats among them. The lattice of a quantized float image holds the quantized integers under a float element type, and the stream codes again from those. The scaled H-compress tiles stay whole, since their pixels are not their coefficients. The gzip tiles wait on the deflate recorder. The 32-bit crystals cost more than the 16-bit ones on the same field. The planes split a 32-bit element into two 16-bit words, and the tower codes both.

`fits_read_check` passes 258 checks. They cover every BITPIX, the units of a file, and Rice, PLIO, H-compress and raw tiles with a short last tile. They cover a tile with a foreign byte, random groups, a table, and headers of no data.

## Each image a lattice of its own, in a shard (R8)

A FITS file of many images gave one crystal of its first image. The construction set kept every other image raw. A trial stacked the images of one shape along t, and the tower lifted each chip against the next. On j6la01umq_raw that cost 760,468 bytes over a lattice for each image. Encode time doubled and peak memory rose by 51,248 KB. The trial went back out.

A shard (`.ksh`) now holds such a file. It holds a crystal for each image in the file's order, then one construction set, the file less every image. Each crystal's seal holds the roots of that set. A start tag, the part's kind and its bytes, opens each part, and an end tag stops the shard.

The encoder puts each crystal on the disk once it checks, and so holds one image at a time. The bridge writes the file again one span at a time and checks its CRC-32 over the spans. A decode streams the file to the disk and never holds it whole. A member, `-m`, still gives one crystal of one image.

The table gives the 11 files of the corpus that hold two or more images. Bytes are the crystal and set, or the shard. Peak memory is in kilobytes.

| file | bytes | before | shard | encode ms, before | encode ms, shard | peak, before | peak, shard |
|---|---|---|---|---|---|---|---|
| j6la01umq_raw | 34,344,000 | 25,365,158 | 16,401,002 | 5,190 | 10,070 | 134,032 | 124,288 |
| j6lk02wkq_raw | 34,344,000 | 24,891,314 | 15,485,914 | 4,970 | 9,590 | 133,024 | 121,296 |
| j6mf10a2q_raw | 34,344,000 | 21,317,238 | 8,266,066 | 3,400 | 6,410 | 125,840 | 108,720 |
| j6mf19qdq_raw | 34,344,000 | 21,312,682 | 8,252,958 | 3,380 | 6,400 | 125,840 | 108,704 |
| o4sp040b0_raw | 74,880 | 72,477 | 70,113 | 0 | 10 | 512 | 528 |
| test0 | 57,600 | 56,749 | 54,169 | 0 | 10 | 512 | 528 |
| test1 | 57,600 | 56,749 | 54,169 | 0 | 10 | 512 | 528 |
| ie6d07ujq_wcs | 28,800 | 31,749 | 34,725 | 0 | 10 | 528 | 528 |
| j94f05bgq_flt | 83,520 | 84,189 | 84,845 | 0 | 20 | 528 | 528 |
| EUVEngc4151imgx | 4,291,200 | 3,802,628 | 577,100 | 110 | 640 | 15,216 | 8,032 |
| NICMOSn4hk12010_mos | 1,198,080 | 1,219,632 | 827,996 | 170 | 460 | 5,024 | 4,160 |
| total | 143,167,680 | 98,210,565 | 50,109,057 | 17,220 | 33,630 | | |

Encode and decode time doubles, since the coder now codes every image and not the first alone. Peak memory falls, since the construction set no longer holds the other images raw.

Two files grow. The images of ie6d07ujq are 32-bit floats, and the coder spends about 11,000 bytes on each 8,192. The images of j94f05bgq are one pixel each, and a crystal's head and seal cost 528 bytes. Both wait on the float coder. The 93 files of one image give the crystal and set they gave before, byte for byte.

Over the 92 files that every codec gives back, the shard build takes 591,763,235 bytes against 639,867,719 before. fpack's best form takes 636,338,880, bzip2 -9 642,130,982, xz -9 662,643,656 and zstd -19 718,842,789. File by file, arto is the smallest on 39 files, up from 37. It loses to xz -9 on 29, to zstd -19 on 19 and to bzip2 -9 on 5.

`fits_read_check` passes 282 checks. The shard case holds a tiled image, a plain image, a table and a plain image in one file. The writer gives the file back whole or a span at a time. An element one off in any image fails, and so does a leaf left out. A tiled image of 4,800 bytes behind one block of table and heap holds the bridge to an image larger than the file after its data.

## Each plane of a wide element a tower of its own (R8)

An element of 32 or 64 bits goes into the lattice as planes of 16-bit words along t. The tower lifted every axis of two or more, t among them. It thus lifted each high word against its low word, which is no neighbor of it. Now each plane is a tower of its own, and the coder codes the planes in turn, each with a new model. The lift along t stays inside a plane, where a real t axis keeps its lift.

A trial that lifted no t at all cut the float files as much. It also cost the JWST ramps 6,943,052 bytes and cube_center 218,380, both 16-bit files of a real t axis. One model shared across the planes came within 688 bytes of a model for each, over 15 files.

| file | element | before | a tower a plane |
|---|---|---|---|
| FGSf64y0106m_a1f | 32-bit integer | 1,133,713 | 649,817 |
| FOCx38i0101t_c0f | 32-bit float | 4,258,433 | 3,480,585 |
| NICMOSn4hk12010_mos | 32-bit float | 827,996 | 664,580 |
| DDTSUVDATA | 32-bit float | 1,015,927 | 967,975 |
| modeling 1904-66_AZP | 32-bit float | 150,264 | 141,888 |
| jw01018003001 nrca1_uncal | 16-bit, t of 12 | 45,561,862 | 45,561,862 |
| cube_center_run1752 | 16-bit, t of 10 | 4,190,161 | 4,190,161 |

Over the 110 FITS files, 17 fall, 92 give the same crystal and set byte for byte, and none grows. The total falls from 593,495,425 bytes to 591,988,949. Encode time and peak memory do not move. Every file comes back byte for byte, but for idcompspec, which stays refused.

## A shard read one part at a time (R8)

The reader of a shard took the whole file into memory before it parsed any part. Now it finds the parts from their tags alone (`krep_shard_indexed`). It reads each part from the disk as it reaches it (`krep_shard_part_read`), and lets the part go before it reads the next. The decode of a shard thus holds one crystal at a time.

| file | decode peak KB, whole | a part at a time |
|---|---|---|
| j6la01umq_raw | 99,376 | 91,136 |
| j6lk02wkq_raw | 97,840 | 89,600 |
| j6mf19qdq_raw | 83,472 | 79,360 |
| NICMOSn4hk12010_mos | 3,104 | 2,560 |
| EUVEngc4151imgx | 6,160 | 5,632 |

The peaks of j6mf19qdq repeat over five runs of each build. Over the 110 FITS files, the bytes are the same for each file, 591,988,949 in all. Every file comes back byte for byte, but for idcompspec, which both builds refuse. The new build refuses a shard cut short, made long or with one bit flipped, and leaves no file.

## A large image in a grid of tiles (R8)

arto's `-M` now sets a memory budget for one crystal, at 16 bytes a lane. An image over the budget goes into a shard as a grid of square tiles. The side is the largest power of two whose tile fits the budget.

The ingest reads each tile from the file by bands of rows. The decode writes each row of a tile at its place in the file. It folds the CRC-32 of each row piece into the file's CRC-32 in file order. A tile of one value throughout has no crystal, and the construction set's grid record holds that value.

The Tarantula mosaic is one float image of 32,000 x 30,000, 3,840,000,000 bytes of data in a file of 3,841,153,920. At `-M 1073741824` the side is 4,096, and the grid has 64 tiles. 18 tiles hold only one value, and so the shard holds 46 crystals. The file comes back byte for byte. Each run is one thread on the Pi 5.

| codec | bytes | encode s | encode peak KB | decode s | decode peak KB |
|---|---|---|---|---|---|
| arto, 4,096 tiles | 1,301,886,848 | 1,061 | 489,088 | 515 | 399,872 |
| xz -9 | 1,362,943,616 | 2,590 | 690,272 | | |
| fpack, lossless | 1,467,748,800 | | 11,488 | | |
| zstd -19 | 1,671,251,046 | 1,801 | 258,656 | | |
| bzip2 -9 | 1,703,503,384 | 2,261 | 7,168 | | |

The tiles cost bytes and time on an image that fits whole. The first AutoFlat flat is 4,109 x 4,096 of 16-bit words. Each run below gives the file back byte for byte.

| budget | bytes | encode ms | encode peak KB | decode ms | decode peak KB |
|---|---|---|---|---|---|
| none, whole | 21,266,567 | 12,680 | 194,352 | 6,410 | 173,392 |
| 67,108,864 | 21,457,721 | 14,570 | 59,856 | 7,180 | 48,640 |
| 16,777,216 | 21,707,399 | 13,800 | 16,592 | 6,830 | 12,288 |

A tile 2,048 lanes wide puts each column's lanes 8,192 bytes apart. The tower's y pass then reads each value from 2 sets of the Pi's L1 cache. Its share of the encode rises from 7 to 20 of each 100 samples. A gather of 16 columns at once removes that cost, and a later entry measures it.

The file read skips the page cache (`O_DIRECT`), and each read waits on the disk. A read of one row at a time took 16,453 waits. A band of rows at a time takes 202.

Over the 110 FITS files with no budget, the bytes are the same for each file, 591,988,949 in all. Both builds refuse idcompspec. The encode takes 392,939 ms against 395,459, and the decode 201,308 against 200,348. The encode peak of the m13 files rises from 1,024 KB to 1,536 KB in 9 runs of 10. The pool's pages are the same in both builds. The new build touches two more pages of its own code, and each fault maps 512 KB of the program's file.

A test file of four images holds tiles of one value in each image. Under two budgets it gives 90 and 309 crystals and comes back byte for byte. A flip of any of 40 bytes across its construction set makes the decode refuse it and leave no file.


## The host's tower lifts 16 columns at once (R8)

The host's tower lifted one line at a time along each axis. Along y the values of a line lie a row apart. In a row of a power-of-two width they fall in 2 sets of the Pi's L1 cache, and each value missed. The next column shares those cache lines and missed again.

Along each axis but x the tower now gathers up to 16 neighbor lines along x at once. It steps each line by itself and scatters them back together. The arithmetic of each line is the same, and so are the coefficients. The scratch of a lift is `tower_host_scratch_ints(extent)`: two lines along each axis, times the lines lifted at once there. It is never past two ints a lane, and every caller sizes its scratch by it.

Over the 110 FITS files the bytes are the same for each file, 591,988,949 in all. Each run is one thread on the Pi 5.

| run | encode ms | decode ms | largest encode peak KB |
|---|---|---|---|
| 110 files, one line at a time | 401,369 | 200,065 | 526,608 |
| 110 files, 16 columns at once | 387,767 | 196,969 | 527,552 |
| JWST frame 2,048 x 2,048, one line | 34,090 | | 527,552 |
| JWST frame 2,048 x 2,048, 16 columns | 30,210 | | 527,552 |

The 944 KB rise of the largest peak is the scratch of 16 columns of a whole image of 4,096 rows.

The AutoFlat flat in tiles, before and after. The bytes and peaks are the same, and each run gives the file back byte for byte.

| budget | encode ms before | encode ms after | decode ms before | decode ms after |
|---|---|---|---|---|
| 67,108,864 | 14,550 | 13,140 | 7,190 | 6,480 |
| 16,777,216 | 13,780 | 13,230 | 6,750 | 6,460 |

The Tarantula mosaic at `-M 1073741824` gives the same shard, 1,301,886,848 bytes in 46 crystals, and comes back byte for byte.

| run | encode s | encode peak KB | decode s | decode peak KB |
|---|---|---|---|---|
| one line at a time | 1,061 | 489,088 | 515 | 399,872 |
| 16 columns at once | 929 | 488,320 | 449 | 400,384 |

The decode peak rises 512 KB, one fault of the program's file.

The bench program `bench_kcr` from before and after gives the same bytes for the 5/3, 9/7-M, 13/7 and one-floor towers. It ran on two crops of the flat, 2,048 x 1,024 and 700 x 613, and each decodes back exactly.

## The caller owns the coder's cells (R8)

The coder kept the stream of its last encode in cells of its own until its next encode. They kept the whole stream of the last crystal through the check that reads the crystal back, and two threads could not encode at once. The caller now owns the cells. The ingest gives them back once the crystal is on the disk, and a part of a shard once the shard holds a copy.

Over the 110 FITS files the bytes are the same for each file, 591,988,949 in all. The encode takes 388,156 ms against 388,455, and the decode 197,516 against 197,357. The peaks of the encode fall where the stream is large:

| file | encode peak KB before | encode peak KB after |
|---|---|---|
| JWST frame 2,048 x 2,048 | 526,592 | 483,216 |
| first AutoFlat flat | 193,408 | 173,424 |

The decode reads no coder's cells, and its peaks are the same.

## A TIFF over the budget in a grid of tiles (R8)

A TIFF whose crystal does not fit `-M` now goes into a shard as a grid of tiles, as a FITS image does (commit 2d70c09ad, 15 December). A tile is a block of whole chunks on every page. Only chunks that come back from their samples take a grid, and every page must cut its chunks alike.

The construction set holds the file less its chunks, a part for each chunk, and a record of each chunk's kind and first element. No part of it depends on the grid. The shard's head now names the parent's format, since a grid of constant tiles holds no crystal to name it.

B05_raw.tif is the Sentinel-2 band B05 with page 0 uncompressed, 75,939,408 bytes. mosaic.tif is a bench file of 253,759,434 bytes. Each run gives the file back byte for byte.

| file | run | bytes | encode s | encode peak KB | decode s | decode peak KB |
|---|---|---|---|---|---|---|
| B05_raw.tif | whole | 40,350,059 | 16.83 | 327,568 | 8.44 | 299,920 |
| B05_raw.tif | grid, `-M 67108864` | 41,036,890 | 21.52 | 52,480 | 10.52 | 43,520 |
| mosaic.tif | whole | 98,581,326 | 68.95 | 1,185,872 | 34.88 | 1,183,616 |
| mosaic.tif | grid, `-M 67108864` | 101,581,022 | 69.36 | 15,152 | 33.73 | 12,800 |
| mosaic.tif | grid, `-M 268435456` | 99,918,498 | 70.27 | 60,720 | | |

Over the 110 FITS files the crystals are the same. Each of the 11 shards is 4 bytes longer for the head's new word. The encode takes 383,140 ms against 382,950, and the decode 194,357 against 194,618. The peaks are the same. `tiff_shard_check` ran 243 checks.

## Deflate chunks that zlib wrote come back byte for byte (R8)

`deflate_zlib_encode` (`codecs/deflate`) writes a zlib stream as zlib 1.3.1 does (deflate.c and trees.c). It covers every level from 1 to 9, and every memLevel, window and strategy. `deflate_zlib_check` holds it to 6,201 streams of zlib 1.3.1 itself, and a sweep of 45,360 more streams also matched (commit 35d84553b, 16 December).

The TIFF read finds each Deflate chunk's settings by a search that the stream's header narrows. It writes the chunk again to check it, and keeps the four settings in the chunk's part. A file with a chunk that zlib did not write keeps no side bytes and takes no grid. Adler-32 and CRC-32 now each have one copy, in `zip_crc.c` (commit ee96d538a).

B05.tif is the Sentinel-2 L2A band B05 as a COG, 47,586,267 bytes under Deflate level 6 with Predictor 2. Before, it read but had no bridge. It now takes 40,350,524 bytes and comes back byte for byte. The encode rose from 16.5 s to 25.0 s and the decode from 8.1 s to 12.2 s. As a grid at `-M 33554432` it takes 41,037,355 bytes, with an encode peak of 51,648 KB. Uncompressed TIFFs keep their bytes, times and peaks.

## Samples outside the image as runs of one value (R8)

A chunk at the right or bottom edge of an image holds samples outside it, which only the file gives. A writer most often fills them with one value. A chunk's part now holds them as runs of one value where the runs take fewer bytes, after a form byte (commit d697a397f, 16 December).

| file | run | bytes before | bytes after |
|---|---|---|---|
| B05.tif | whole | 40,350,524 | 37,192,002 |
| B05.tif | grid, `-M 33554432` | 41,037,355 | 37,878,833 |

B8A.tif and B05_raw.tif each take 3,158,522 bytes less, and float.tif 342,576 less. The grid's encode peak on B05.tif falls from 51,904 KB to 36,080 KB. The times are the same. Bench files whose padding changes sample to sample pay the form byte: pages.tif 27 bytes more, stack.tif 54 and the tiles 8.

## COG overviews derived from the array (R8)

After the runs, the construction set of B05.tif still kept its four overview pages. Their Deflate streams take 12,496,997 bytes. The overview tiles come first in the file: page 4 starts at byte 3,562, and page 0 at 12,500,559.

| page | size | tile | Deflate bytes |
|---|---|---|---|
| 0 | 5,490 x 5,490 | 512 | 35,085,708 |
| 1 | 2,745 x 2,745 | 256 | 9,298,700 |
| 2 | 1,373 x 1,373 | 256 | 2,408,424 |
| 3 | 687 x 687 | 256 | 626,088 |
| 4 | 344 x 344 | 256 | 163,785 |

Each overview is a function of page 0. These rules hold on every sample of B05.tif and B8A.tif, proved by an exact check of each:

- Page 1 is the mean of page 0 over rows 2y to 2y+1 and columns 2x to 2x+1. It leaves out the no-data value 0 (GDAL_NODATA), and rounds half up: (sum + n/2)/n. GDAL 3.10.3's RegenerateOverview under AVERAGE gives the same samples.
- Pages 2 to 4 are each the mean of the page above over rows 2y-1 to 2y+1 and columns 2x-1 to 2x+1. The image cuts each window, and the no-data value and rounding are the same. GDAL 3.10.3 does not give these samples.
- All 291 tiles of each file are zlib 1.3.1 streams under level 6, memLevel 8, window 15 and the default strategy.

The read now builds each level from these rules and compares it with the file. A page that matches keeps only its chunks' parts. The bridge makes each level from the one above and writes its chunks again. The first page off its rule keeps its bytes, with every page after it.

A bit of the leaf's stored word names the derived pages. A file with none thus holds no byte for them. In a grid the levels count against `-M`. Where they leave no row of chunks, the ingest builds the construction set again without derived pages (commit ab483cf8c, 16 December).

Against the build before (d697a397f), on the Pi 5, one run at a time. Each run gives the file back byte for byte.

| file | run | bytes before | bytes after | encode s | decode s | encode peak KB | decode peak KB |
|---|---|---|---|---|---|---|---|
| B05.tif | whole | 37,192,002 | 24,697,272 | 25.03 to 27.84 | 12.26 to 13.50 | 311,344 to 287,472 | 296,784 to 284,496 |
| B05.tif | grid, `-M 33554432` | 37,878,833 | 26,178,623 | 29.60 to 29.21 | 13.81 to 13.22 | 36,464 to 30,208 | 49,664 to 27,648 |
| B8A.tif | whole | 36,918,619 | 24,633,396 | 25.31 to 28.30 | 12.40 to 13.69 | 311,120 to 287,472 | 296,784 to 284,496 |
| B8A.tif | grid, `-M 33554432` | 37,587,138 | 26,092,983 | 29.91 to 29.60 | 13.97 to 13.45 | 36,512 to 30,512 | 49,152 to 27,648 |
| B05_raw.tif | whole | 37,191,537 | 24,696,807 | 16.60 to 19.46 | 8.37 to 9.65 | 309,856 to 295,984 | 296,784 to 284,496 |
| B05_raw.tif | grid, `-M 33554432` | 37,878,368 | 26,178,158 | 20.58 to 20.22 | 10.01 to 9.34 | 34,432 to 28,960 | 37,376 to 21,504 |

The seven bench files of `tiff_grid/src` keep their bytes, times and peaks. Whole, the three COGs take about 3 s more to encode and 1.3 s more to decode. A profile of B05_raw.tif's encode gives the cause. `deflate_zlib_longest` and `deflate_zlib_encode` take 7.8 of each 100 samples. The read writes each overview chunk again to prove its replay, and the bridge writes it again. The record tries the settings of the chunk before first, and thus codes each chunk once.

The bench refuted two first builds, and both changed:

- A count byte led the parts in every file, and each file with no overviews grew 1 byte. The stored word's bit replaced it.
- The grid's encode peak on B05.tif at `-M 33554432` was 48,224 KB. The walk over the tiles and the bridge's pass each took the levels on new pool pages. On the temporary tier the peak fell to 28,192 KB.

The level builder read each sample a byte at a time, and 34 of each 100 of its samples waited on that load. A read of each width at once cut its share of the encode from 3.9 to 2.5 of each 100. `tiff_bridge_check` passes 275 checks, `tiff_shard_check` 464 and `tiff_subfile_check` 11. `fits_read_check` passes 282.

## A zarr store read by arto (R8)

The arto program took only a regular file, and a zarr store is a folder. It now takes any path that exists, and the read finds the format (commit fabb5ee40). A folder that holds no dataset fails in the read and leaves no crystal. A store's path may end in slashes, and the crystal then goes beside the store.

The sample is the organoid light-sheet OME-Zarr of the cell tracking example. It is the mini cut of Zenodo record 22078388, under CC BY 4.0. `examples/cell_tracking/maint/fetch_open_sample.py` fetched it and checked it against the record's MD5.

It is zarr v3 and OME-Zarr 0.5: uint16 on t c z y x, 5 x 2 x 76 x 389 x 610. Each (t, c) volume is one chunk, under `bytes` then `zstd` at level 0, with no checksum. libzstd takes level 0 as its default, level 3. Four more levels halve y and x and keep z. They round down (389 to 194), and the metadata names no rule for them. The 50 chunks of the five levels hold 112,500,084 bytes.

arto reads channel 0 of level 0. One run on the Pi 5:

| what | bytes |
|---|---|
| raw | 180,340,400 |
| the store's zstd chunks | 44,300,011 |
| arto's crystal | 37,971,784 |

The encode takes 34.00 s with a peak of 927,744 KB. `arto -t` verifies every node of the crystal's seal. `arto -d` refuses it: the zarr reader fills no side bytes, and the crystal has no bridge.

## libzstd 1.5.7 against the zarr store's zstd chunks (R8)

A zarr bridge must write each chunk's zstd frame again byte for byte. This run took libzstd 1.5.7, the version of Python 3.14's `compression.zstd` and of Debian's package. It decoded each of the 50 chunks of the organoid store and coded the data again at level 3.

| level of the pyramid | chunk data bytes | frames back byte for byte |
|---|---|---|
| 0 | 36,068,080 | 0 of 10 |
| 1 | 8,993,840 | 0 of 10 |
| 2 | 2,217,984 | 0 of 10 |
| 3 | 542,944 | 1 of 10 |
| 4 | 132,848 | 7 of 10 |

Every frame names its content size in 4 bytes, and holds no checksum and no dictionary. The frames of levels 3 and 4 are one segment. Those of levels 0 to 2 name a window of 2 MiB. The other levels from -5 to 22 write none of the frames tried again.

Where a frame differs, it differs in a block, and only by a few bytes. In the level 3 frame of (t 0, c 0), block 0 is the same, and block 1 takes 23,311 bytes against 23,310. In the level 4 frame of (t 1, c 0), block 0 takes 20,813 bytes against 20,802. A streamed encode, with the size pledged and the data in steps of 65,536, 131,072 or 1,048,576 bytes, gives the same frames as the one-shot encode. Which writer and which libzstd wrote the store is open. Status: measured; nothing replays zstd yet.

A walk of each block's sections finds where the two writers part. Both code the literals by Huffman in 4 streams, and the three codes of the sequences by FSE. The count of literals and the count of sequences differ. In the level 4 frame of (t 1, c 0), the file holds 3,919 literals and 13,279 sequences, and 1.5.7 holds 3,906 and 13,254. The parse differs, and the entropy stage does not.

libzstd 1.5.7 then coded three chunks at level 3 under one changed setting at a time. It tried 1, 2 and 4 worker threads, each of the 9 strategies, and each hash, chain and search log. It also tried each minimum match and window. No setting writes the level 4 frame of (t 1, c 0) or the level 3 frame of (t 0, c 0) again. Level 3 writes the level 4 frame of (t 0, c 0) again, and there most settings change nothing. The double-fast search of level 3 reads neither the search log nor a large chain log.

The next test is an older libzstd, which numcodecs and c-blosc carry inside them.

This run built six releases from their tags: 1.4.9, 1.5.0, 1.5.2, 1.5.4, 1.5.5 and 1.5.6. A harness calls each library once a chunk, as a zarr codec does, at level 3 with no checksum. It tries both `ZSTD_compress` and `ZSTD_compress2`, and the two give the same frames in every release.

| libzstd | frames back byte for byte, of 50 |
|---|---|
| 1.5.2 | 50 |
| 1.5.4 | 50 |
| 1.5.5 | 50 |
| 1.5.6 | 50 |
| 1.5.7 | 8 |

The command lines of 1.4.9 and 1.5.0 write none of the frames again, under the same level and with no checksum. The command lines of 1.5.2 to 1.5.6 write every frame of levels 2 to 4 again, but none of levels 0 and 1. Those chunks hold 36,068,080 and 8,993,840 bytes, and the command line reads its input in pieces. With `--single-thread` the result is the same.

The store's writer thus used a libzstd from 1.5.2 to 1.5.6, in one call a chunk. 1.5.7 changed the search of level 3, and this run did not try 1.5.1. A zarr bridge for this store must code each chunk as those releases code it, and record which search it took. Status: measured.

## orior writes libzstd's level 3 frames again (R8)

`zstd_libzstd_encode` in `includes/codecs/zstd` follows the level 3 path of libzstd 1.5.2 to 1.5.6 step for step. That path is the double-fast search, then the Huffman and FSE stages. Its recipe is the level and the checksum flag, and it writes a frame or stops at the first byte that differs from the original.

`zstd_libzstd_check` runs 39 checks against each of the libzstd builds 1.5.2, 1.5.4, 1.5.5 and 1.5.6. Over 17 inputs, levels -1 to 5, with and without a checksum, libzstd chose the double-fast search for 90 frames. The port writes all 90 again byte for byte, and refuses the other 148 records, which take another search. The decoder of orior reads all 90 frames. The encoder of orior takes each of the 17 inputs back and forth.

| writer, the 50 zstd chunks of the organoid store, 112,500,084 bytes | frames back byte for byte | time of 3 runs, ms | peak memory, KiB |
|---|---|---|---|
| orior, clang 19 with thin LTO | 50 | 3,660 to 3,670 | 45,568 |
| orior, gcc 14 with LTO | 50 | 4,430 to 4,460 | 45,568 |
| libzstd 1.5.6, one call a chunk | 50 | 2,720 to 2,800 | 64,496 to 64,880 |

Each byte order read and write of the zstd coders now goes through MMgr's endian tables, and the two timings above include that change. Before it, clang took 4,090 ms and gcc 4,550 ms. Under LTO each read of a fixed width becomes one load, and no call of the encoder stays out of line. Status: measured; the zarr reader does not yet record a recipe for each chunk.

## 2026-12-16

## No archiver takes a byte off arto's crystals (R3)

A crystal is the output of a coder, and so no general coder must find a byte to take from it. This run gave six crystals to xz `-9e`, zstd `-19 --ultra -22`, bzip2 `-9` and 7z `-mx=9`. zstd took 3,588 to 60,013 bytes off each crystal. The bytes it took were the parts of the file outside the coder: the seal's nodes, the construction set's side bytes, and the heads. Four changes now code each of those parts:

- **The coder in segments.** Each floor of the tower with 2^16 values or more codes each of its classes as a segment of its own. A segment codes on a worker from a copy of the plane's model, and the class cells merge back after the floor. The head segment holds the root and every smaller floor. The stream opens with the length of each segment but the last.
- **The range coder's ends.** The range coder writes no lead byte, and its last value is the shortest in its range. A crystal holds no chunk offsets: each chunk is 32,768 bits of the stream, and the reader counts their places.
- **The seal's nodes as signa runs.** `kcr_signa.c` codes the lane nodes and the chunk leaves. Each node is the same as the one before, new, or the same as one further back, at a distance that it codes. A repeated node thus takes a few bits.
- **The construction set's members as LZ and range code.** `kcr_bytes.c` cuts the member tables, the names and the side bytes into literals and matches with the deflate matcher. The kcr range coder then codes each token in the context of the tokens before it. A literal takes the byte before it as its context.
- **The heads as numbers.** The crystal's head, the construction set's head and each shard tag hold their values as numbers of 7 bits a byte, the low bits first.

arto has two builds, the host's and the device's. clang built both builds with thin LTO. The host build runs with no device, and the device build runs the lift and the lower on the GPU. The two builds write the same crystals byte for byte.

The host's numbers come from two machines. One is a Raspberry Pi 5 of 8 GB, with an NVMe disk on its PCIe cap. The other is a Windows PC with an Intel Core i7-5960X, 64 GB and an RTX 3070. The device's numbers come from the PC and its RTX 3070. Every number below comes from the PC, and the Pi does not yet have them.

| file | crystal before | crystal now |
|---|---|---|
| SDSS cube (`cube_center_run1752_camcol1_f360_2-5-800-800.fits`) | 4,447,513 | 4,432,120 |
| Keck LRIS (`LR.20051204.41155.fits`) | 5,047,804 | 5,026,455 |
| HST ACS (`j6la01umq_raw.fits`) | 16,915,700 | 16,821,888 |
| JWST NIRCam (`jw01018003001_02101_00001_nrca1_uncal.fits`) | 50,859,086 | 50,722,131 |
| Sentinel-2 `B05.tif` | 25,384,111 | 25,321,197 |
| Sentinel-2 `B8A.tif` | 25,301,923 | 25,238,646 |

The seconds of each run on the PC. "Before" is the host build before the four changes:

| file | host encode before | host encode now | device encode now | host test before | host test now | device test now |
|---|---|---|---|---|---|---|
| SDSS cube | 2.92 | 1.46 | 1.26 | 1.33 | 0.65 | 0.77 |
| Keck LRIS | 2.99 | 1.58 | 1.98 | 1.90 | 0.72 | 0.84 |
| HST ACS | 12.07 | 5.86 | 5.02 | 7.65 | 2.47 | 2.38 |
| JWST NIRCam | 33.25 | 16.47 | 13.22 | 16.57 | 6.26 | 4.52 |
| `B05.tif` | 34.14 | 17.86 | 17.02 | 12.11 | 7.89 | 7.52 |
| `B8A.tif` | 24.96 | 18.02 | 17.37 | 11.80 | 8.03 | 7.69 |

What each archiver adds to each crystal now, in bytes. Every number is above 0, and so each archiver makes every crystal larger:

| file | xz | zstd | 7z | bzip2 |
|---|---|---|---|---|
| SDSS cube | +284 | +115 | +487 | +20,358 |
| Keck LRIS | +313 | +130 | +475 | +23,062 |
| HST ACS | +896 | +400 | +1,196 | +73,244 |
| JWST NIRCam | +2,573 | +1,174 | +3,344 | +223,833 |
| `B05.tif` | +1,315 | +595 | +1,700 | +112,073 |
| `B8A.tif` | +1,314 | +592 | +1,694 | +112,958 |

On the HST file the side bytes are mostly FITS header text. The construction set codes them in about 44 KB, and xz codes the same bytes in 47,308. `arto -t` passes on all six crystals. `arto -d` gives back the HST file and `B8A.tif` byte for byte. Status: measured.

`arto -p` gives the milliseconds of each phase of a run. On `B05.tif` on the PC, after the coder in segments:

| build | side | read | lift | code | seal | decode | lower | write back | total |
|---|---|---|---|---|---|---|---|---|---|
| host | 5,297 | 1,335 | 696 | 2,971 | 658 | 2,826 | 713 | 4,691 | 19,433 |
| device | 5,442 | 1,153 | 128 | 2,446 | 424 | 2,542 | 146 | 4,104 | 16,616 |

The device lifts and lowers on the GPU, and the two builds share every other phase. The side phase reads each Deflate chunk and writes it again under each zlib setting until one gives its stream. With that write left out, the side phase takes 1,390 ms. The write of the chunks thus takes about 3.9 s of the side phase, and the write back writes each chunk again. Both run one chunk at a time. Status: measured; the chunks on the workers are next.

## 2026-12-17

## A TIFF's chunks on the workers (R8)

arto's side pass, its tile read and its write back each took a TIFF's chunks one at a time. Each now takes them in batches on the workers, one chunk to a worker:

- **The side pass.** The main thread fetches the streams of a batch. Each worker inflates its chunk and searches the zlib settings that write the stream again. It then undoes the byte order and the Predictor. The main thread takes the chunks in the page's order for the overviews, the record and the check of constant chunks.
- **The tile read.** Each worker decodes its chunk into its own rows of the tile.
- **The write back.** The main thread fills the chunks of a batch and adds them to the overviews in turn. Each worker then writes its chunk's stream again. The main thread gives the streams to the sink in the file's order.

Each search tries the settings of the first chunk first. Thus the settings that a chunk records do not depend on the count of workers. The main thread takes again each chunk that a worker does not decode or whose settings it does not find. It then gives the file's reason. A run of items takes every processor where `$TESSERA_RUN_PROCESSORS` names no count.

`B05.tif` and `B8A.tif` give the same crystals byte for byte as before, on both builds, and `arto -d` writes both files again byte for byte. A DICOM zip of 12 slices comes back byte for byte, and its crystal is the same on 1 worker and on 16. `tiff_shard_check` passes 464 checks with a runner that takes the items in order. Its side pass, tile read and write back thus take the batch paths.

The phases of `B05.tif` on the PC of the ledger of 16 December, in ms. Each number below is the least of three runs, and other work ran on the PC at the time. The host build ran with `-M 50327272` and the device build with `-M 67108864`:

| build | when | side | read | lift | code | seal | decode | lower | write back | total |
|---|---|---|---|---|---|---|---|---|---|---|
| host | 16 December | 5,297 | 1,335 | 696 | 2,971 | 658 | 2,826 | 713 | 4,691 | 19,433 |
| host | now | 2,428 | 893 | 727 | 2,910 | 688 | 2,914 | 703 | 2,314 | 14,125 |
| device | 16 December | 5,442 | 1,153 | 128 | 2,446 | 424 | 2,542 | 146 | 4,104 | 16,616 |
| device | now | 2,220 | 776 | 118 | 2,583 | 374 | 2,609 | 141 | 2,104 | 11,561 |

The side pass still takes each chunk in turn on the main thread, after its batch. The coder's code and decode are now the largest phases. Status: measured.

## The arto program mounts its crystals' parents (R3)

`arto -F <folder> <crystals...>` shows each crystal's parent as files at `<folder>/<crystal>.parent`, read only. These are the names that `arto -d` writes. The list of files comes from each crystal's head and construction set, with no decode. The bridge writes a parent into a cache only when a reader opens one of its files. A read waits for its own bytes alone, a block of 64 KiB at a time. The mount ends at `fusermount3 -u`, and the program then removes the files that it wrote.

The platform serves the tree through FUSE on Linux, with no libfuse and no C library (`platform_mount.h`, `linux_mount.c`). The program fusermount3 mounts the folder and hands the descriptor of `/dev/fuse` back over a pair of sockets. The platform's `kernel_socketpair` makes the pair. The bridge hands each piece to `EntryFileHeard` as the piece reaches the disk. Every request and reply holds to the kernel's `fuse.rst`, fuse(4), and `fs/fuse` of Linux 6.18.

The runs below are on the Raspberry Pi 5, on its NVMe disk, with the host build:

| crystal | parent | files | through the mount |
|---|---|---|---|
| `hst.kcr`, a shard | HST ACS `j6mf19qdq_raw.fits`, 34,344,000 bytes | 1 | the same as the original |
| `jwst.kcr`, a shard of 2 x 2 tiles at `-M 268435456` | JWST NIRCam, 100,716,480 bytes | 1 | the same as the original |
| `b05.kcr` | `B05.tif`, 47,586,267 bytes | 1 | the same as the original |
| `ljpeg12.kcr` | a DICOM series of 3 slices | 3 | the same as `arto -d` writes |
| `signed16whole.kcr` | a DICOM series of 3 slices | 3 | the same as `arto -d` writes |

The program exits 0 after `fusermount3 -u`, and the cache holds no file after it. A build with ASan and UBSan gives the same run with no report. Each crystal stays the same as main's: 28 of 28 files of the recheck give main's crystal and come back byte for byte. `mount_check.sh` passes 21 checks.

A read waits for the pieces before it in the bridge's order. Each time below is a read of 1 MiB on a fresh mount, in milliseconds:

| parent | where the read starts, in bytes | ms | `arto -d` of the whole, ms |
|---|---|---|---|
| JWST cube, 2 x 2 tiles | 0 | 4,010 | 8,050 |
| JWST cube, 2 x 2 tiles | 50,356,224 | 8,090 | 8,050 |
| `B05.tif` in tiles, `-M 67108864` | 0 | 9,304 | 9,085 |
| `B05.tif` in tiles | 4,194,304 | 7,330 | 9,085 |
| `B05.tif` in tiles | 13,631,488 | 1,044 | 9,085 |
| `B05.tif` in tiles | 23,068,672 | 2,133 | 9,085 |
| `B05.tif` in tiles | 32,505,856 | 4,742 | 9,085 |
| `B05.tif` in tiles | 41,943,040 | 5,543 | 9,085 |
| `B05.tif` in tiles | 46,137,344 | 7,007 | 9,085 |

Each JWST tile spans all 12 frames. The file runs frame by frame, and so its first MiB waits for the top row of tiles. A TIFF shard writes its full image's tiles in file order. In `B05.tif` the full image starts at byte 12,500,559, after the overviews. The bridge rebuilds the overviews from the image (`tiff_derived.c`), and they reach the disk last. The first MiB thus waits for the whole file.

`B05.tif` in tiles at `-M 67108864` takes 25,321,197 bytes. Its single crystal takes 24,642,252 bytes and its construction set 3,387, together 24,645,639. The tiles thus cost 675,558 bytes on this file.

One gap remains, the same as libfuse's. The program fusermount3 mounts the folder before it hands the descriptor over, and a kill between the two leaves a folder that does not answer. Killed at the first sight of the mount in `/proc/self/mountinfo`, 13 of 20 servers left one. Killed once the mount answered, 0 of 20 did. Status: built and measured.

## The large floors in strips of 64 columns, and one copy of the shard's roots (R3)

Each floor of 2^16 values or more now codes in strips. A strip is 64 columns of one band, and it codes the band's rows from top to bottom, one row in each round. Strip k of a band starts one round after strip k − 1. The west and north-west neighbors of a value are thus in an earlier round. The north-east neighbor is in the same round, in the strip to its right, and the strips of a round go from right to left.

Thus every strip reads the same neighbors that the serial walk reads. A device can code the strips of a round at the same time.

The strips of a floor share one model. Each strip reads the slow estimates of the shared model, and it keeps a model of its own:

- **Its own probabilities.** A strip takes the shared cells of its class when it starts.
- **A mixer of seven inputs.** The inputs are the strip's three estimates, the shared model's three slow estimates, and a bias.
- **An APM.** It refines the mixer's chance of a 1, by step and bucket.
- **Small mixers.** One mixes the mantissa bits and the sign bit from the strip's estimate and the shared slow estimate.

A strip that starts after the first takes the mixers and the APM of the strip to its left. After each round, each shared cell learns the round's decisions as counts of 0s and 1s. Each step while its count is young goes in turn, and the rest go at once. Thus the order of the round's decisions changes nothing.

The smaller floors code in one segment, the head, with a mixer of four inputs and an APM. `kcr_core.h` and `kcr_strip.h` hold the range coder, the contexts and the strip's value. Both builds compile the same text of them, and a GPU thread codes the same bytes as a host thread.

A crystal in a shard now holds two roots of its seal: the sample root and the stream root. The side root and the members root belong to the shard's one construction set. The reader computes them from the shard's last part before it checks the sample root, and the sample root seals all four. With a copy of those two roots in each crystal, zstd takes 135 bytes off the HST shard of 30 crystals. The shard's format word is now 6. A crystal file of its own still holds all four roots.

Every number below comes from the PC (Intel Core i7-5960X, 64 GB, RTX 3070). The Pi does not yet have them. The bytes of each crystal, before and now:

| file | crystal before | crystal now | change |
|---|---|---|---|
| SDSS cube | 4,432,120 | 4,423,453 | −0.20% |
| Keck LRIS | 5,026,455 | 4,999,756 | −0.53% |
| HST ACS | 16,821,888 | 16,796,951 | −0.15% |
| JWST NIRCam | 50,722,131 | 50,695,955 | −0.05% |
| `B05.tif` | 25,321,197 | 25,222,581 | −0.39% |
| `B8A.tif` | 25,238,646 | 25,138,640 | −0.40% |

The host build and the device build write the same crystals byte for byte. Each crystal is the same byte for byte at 1, 4 and 16 processors (`$TESSERA_RUN_PROCESSORS`). `arto -t` passes on all six, and `arto -d` gives back the HST file byte for byte. A DICOM zip of 12 slices gives the same crystal on both builds, and each of its members comes back byte for byte. All 107 members of the full series come back byte for byte at `-M 1073741824`. The coder alone codes two zarr residual files of the host's organoid store: `l1c0` in 11,596 bytes against 15,796 in one segment, and `l2c0` in 605 against 747.

The seconds of each run, encode and test:

| file | host before | host now | device now |
|---|---|---|---|
| SDSS cube | 1.54 / 0.87 | 3.54 / 1.65 | 3.12 / 1.57 |
| Keck LRIS | 1.72 / 0.82 | 3.90 / 1.99 | 3.75 / 1.90 |
| HST ACS | 6.19 / 2.68 | 13.73 / 6.55 | 12.87 / 6.00 |
| JWST NIRCam | 18.34 / 6.91 | 42.82 / 19.32 | 40.05 / 17.40 |
| `B05.tif` | 13.74 / 6.67 | 24.63 / 12.11 | 23.00 / 11.19 |
| `B8A.tif` | 14.52 / 6.79 | 24.69 / 12.29 | 23.51 / 11.21 |

The host's encode on 1, 4 and 16 processors:

| file | 1 | 4 | 16 |
|---|---|---|---|
| SDSS cube | 7.06 | 3.63 | 3.46 |
| HST ACS | 25.82 | 13.49 | 14.13 |
| JWST NIRCam | 80.08 | 42.87 | 42.02 |
| `B05.tif` | 52.77 | 26.98 | 24.61 |

On HST the code takes 5,690 ms of the encode's 13,655 and the decode of the read back 5,620. A floor codes about 1.5 million values a second, and more than 4 processors gain nothing. One thread merges each round's counts into the shared model while the others wait.

A GPU thread codes 0.04 million values a second, about 1/50 of a host thread. 1,024 strips at once give 42 million, and 4,096 give 85 million. A tile of 1024 × 1024 has 24 strips on its finest floor. A device coder must thus code many tiles in one launch.

What each archiver adds to each crystal now, in bytes:

| file | xz | zstd | 7z | bzip2 | brotli |
|---|---|---|---|---|---|
| SDSS cube | +283 | +115 | +487 | +19,561 | +9 |
| Keck LRIS | +312 | +130 | +475 | +22,821 | +12 |
| HST ACS | +897 | +400 | +1,196 | +73,225 | +32 |
| JWST NIRCam | +2,573 | +1,174 | +3,341 | +224,787 | +89 |
| `B05.tif` | +1,315 | +592 | +1,694 | +112,282 | +45 |
| `B8A.tif` | +1,308 | +589 | +1,688 | +112,475 | +45 |

Every number is above 0, and so each archiver makes every crystal larger. brotli runs at `-q 11 -w 24`. It comes nearest, because each crystal of a shard still opens with its own k-file head and the parent's words.

Status: measured. The coder on the GPU is next.

## The large floors on the GPU, a warp to each strip (R3)

The device build now codes each plane's large floors on the GPU. `compression_floors.cu` holds the kernel and its job, and the engine and arto both link it. The host codes the heads. Then it carries the plane's values, the shared model and the head's APM in. An encode carries the strips' bytes out, and a decode carries the plane's values out. The crystals are the same byte for byte as the host's.

A warp codes each strip. The mix of a step reads the cells of that step alone, and the decision of the step changes them alone. Thus each of the 32 threads mixes one step of the value at the same time. Then the threads code the decisions alike, from their registers, and each thread learns its own step. The three slots of the mantissa and the sign go the same way.

On a warp of its own a strip codes 0.38 million values a second. On one thread of its own it codes 0.18 million, and on a thread that shares its warp 0.05 million. A warp runs each branch of each of its strips in turn, and so each strip needs a warp of its own.

Each block of the grid is one warp, and the grid holds a block for each strip of the widest floor. The barrier of the platform's grid separates the phases of a round. After its row, each warp counts the decisions of its strip, a column to each thread. Then the threads of the grid merge each shared cell that has counts.

The step of an estimate now divides in 32 bits. The gap and the count fit in 32 bits, and the quotient is the same. A GPU thread codes about 15% faster, and a host thread about 20% faster.

Where the pool of the device refuses a cell, the job changes nothing. The host's threads then code the floors from the same models, and the bytes are the same.

Every number below comes from the PC (Intel Core i7-5960X, 64 GB, RTX 3070). The crystals and their roots are those of the entry above. The seconds of each run, encode and test:

| file | host | device, floors on the host | device, floors on the GPU |
|---|---|---|---|
| SDSS cube | 3.82 / 1.63 | 3.12 / 1.57 | 2.37 / 1.22 |
| Keck LRIS | 3.91 / 1.87 | 3.75 / 1.90 | 3.40 / 1.63 |
| HST ACS | 13.90 / 6.71 | 12.87 / 6.00 | 9.50 / 4.23 |
| JWST NIRCam | 42.17 / 18.78 | 40.05 / 17.40 | 27.69 / 10.52 |
| `B05.tif` | 23.56 / 11.19 | 23.00 / 11.19 | 21.37 / 10.64 |
| `B8A.tif` | 22.96 / 11.54 | 23.51 / 11.21 | 21.21 / 10.26 |

The SDSS cube goes as 4 tiles of 45 to 60 strips. The largest tile's floors take 342 ms to encode and 296 ms to decode, about 0.33 ms a round. The rounds of a tile run in turn, and one tile fills about 60 of the GPU's 46 × 16 places for a warp. The GPU codes 82 million values a second with 368 strips at once, and 87 million with 736.

Status: measured. Many tiles in one launch are next.

## The host's floors on the ticket ring (R3)

The host codes the heads and the large floors on a ticket ring of embedded_types: the ring of `embed_ticket_ring.h`, read through the tests of `ticket_order.h`. The thread of the code is the grantor, and it grants and pushes each job inside a pass. A worker takes the next ticket by one fetch-add, and it pops that ticket inside a pass. It runs the job, then it drains and releases the place. The grantor also takes tickets in a run. Thus a code has its processors less 1 as workers.

A wait is the backoff of the turnstiles: a pause in the first microsecond, then a sleep on a lane. The workers sleep on one lane, which moves once after the pushes of a run. The grantor sleeps on a second lane, which moves at each release. One lane for both wakes every worker at each push and each release, and a run at 16 processors then takes four times as long.

A round of a floor has two runs. Before the first run, the grantor codes the first column of each strip. In the first run, each strip codes the rest of its row, a job to each strip, and it lists the decisions of its values. In the second run, each part of the merge counts the decisions of its own cells from each list. Then each cell that the round touched learns its counts.

A part takes the blocks of 64 cells whose order is the part over the count of parts, and so no two parts write one line. The count of parts is a power of two, the largest at or below the threads of the ring, and 16 at most. Each part reads every list. Thus the work of the merge grows with the parts, and a ring of 4 threads has 4 parts.

The crystals are the same byte for byte. All six files give the roots of the entries above, on the host and on the device.

Every number below comes from the PC (Intel Core i7-5960X, 64 GB, RTX 3070). The seconds of an encode of the SDSS cube with its read back, at each count of processors. The two builds ran one after the other, on the same load:

| processors | threads at a barrier | ticket ring |
|---|---|---|
| 16 | 4.12 | 3.95 |
| 8 | 5.29 | 4.03 |
| 4 | 6.60 | 4.54 |
| 1 | 9.69 | 8.12 |

At 16 processors, a round of the SDSS cube's largest tile takes 0.04 ms for the first columns, 0.23 ms for the rows and 0.19 ms for the merge. On one thread the rows take 1.4 ms and the merge 0.3 ms.

The seconds of each run, encode and test, of the six files. The PC had another load in this run. At the same time, `B05.tif` took 37.38 s with the threads at a barrier and 31.04 s on the ring:

| file | host | device, floors on the GPU |
|---|---|---|
| SDSS cube | 3.71 / 1.86 | 2.37 / 1.27 |
| Keck LRIS | 4.16 / 2.10 | 3.10 / 1.65 |
| HST ACS | 13.43 / 7.20 | 9.81 / 4.79 |
| JWST NIRCam | 44.51 / 20.05 | 27.04 / 11.10 |
| `B05.tif` | 28.85 / 12.88 | 23.56 / 11.88 |
| `B8A.tif` | 29.50 / 13.81 | 24.87 / 11.44 |

Status: measured.

## The crystal holds its seal's roots alone (R3)

The organoid zarr store (`organoid_001_mini.ome.zarr`, uint16, 5 levels of 2 channels) went through arto, one crystal for each level and channel. The store's own zstd chunks were smaller than the crystals at levels 2, 3 and 4. A parse of each crystal showed the cause. The seal's lane nodes took 285,903 of the 362,367 bytes of the level 4 crystal of channel 0. The coded samples took 75,684.

The seal stored a 32-byte node for each row, plane and volume of samples and for the lanes. It stored a 32-byte leaf for each chunk of the stream. A node is a signum, and it looks random to every coder. `kcr_signa.c` holds a repeated node once, but few nodes repeat. The decoded lanes and the stream give each node and leaf again, and the four roots seal them all.

Now the crystal holds its head, the four roots and the stream. The reader makes the leaves again from the stream and the nodes from the decoded lanes, and then it compares each root. The tree no longer holds `kcr_signa.c`. The place of a change goes to the `.ksg` beside the file. A file of a type that ksg seals now takes its `.ksg` as it reaches the disk, with no run as with one.

Each new crystal is the old crystal with its nodes and leaves cut out, byte for byte. Its sample root does not change. The runs are on the Raspberry Pi 5, with the host build:

| level, channel | crystal before | crystal now | the store's zstd chunks |
|---|---|---|---|
| 0, 0 | 37,782,779 | 32,907,607 | 44,300,011 |
| 0, 1 | 36,955,703 | 32,086,963 | 43,182,057 |
| 1, 0 | 9,366,725 | 7,001,343 | 9,866,961 |
| 1, 1 | 9,184,573 | 6,820,599 | 9,590,692 |
| 2, 0 | 2,715,189 | 1,550,222 | 2,245,315 |
| 2, 1 | 2,678,676 | 1,513,998 | 2,176,354 |
| 3, 0 | 905,289 | 331,000 | 479,809 |
| 3, 1 | 896,442 | 322,216 | 458,483 |
| 4, 0 | 362,367 | 75,850 | 105,062 |
| 4, 1 | 356,445 | 71,314 | 95,340 |
| all ten | 101,204,188 | 82,681,112 | 112,500,084 |

xz `-9e`, zstd `-19 --long=27`, bzip2 `-9` and brotli `-q 11` each make every new crystal larger. The ten crystals are ten coders' contexts, and no crystal uses another's samples. One crystal of the whole store, with each channel and level in the context of the others, is the next step.

The recheck passes: ksg 2, ljpeg 67, dicom_write 53, fits_read 288, tiff_bridge 275, tiff_shard 464 and tiff_subfile 11 checks, 0 failed. Each of its 28 files gives main's crystal less the nodes, with a `.ksg` that checks, and comes back byte for byte.

A flip of one bit in a root, in the middle of the stream, and in the last byte each failed `arto -t` and `ksg check`. The last byte has only bits past the stream's end. The old seal did not cover them, and a flip there passed `arto -t` before. The reader now refuses a last limb with any bit past the stream's bits.

The level 0 crystal of channel 0, three runs of each build, alternated:

| build | ms | max resident KB | `.ksg` bytes |
|---|---|---|---|
| before | 22,181, 22,378, 22,301 | 929,840 | none |
| now | 21,195, 21,276, 21,352 | 927,296 | 4,177,224 |

A `.ksg` leaf ends at a line feed or at 1,024 bytes. A binary crystal holds a line feed about once in 256 bytes, and so its `.ksg` holds four times the leaves of fixed 1,024-byte leaves. Status: built and measured.

## A zarr store goes into one shard and comes back byte for byte (R8)

arto took a zarr store as one array, and no bridge wrote the store back. A zarr store now goes into a shard (`.ksh`) with a crystal for each image. An image is one of the store's arrays at one channel. The arrays come in the order of their paths' bytes, and so the shard is one file on every system. The construction set's members are the store's files.

A chunk's member holds a record: its zstd level and checksum flag, its image, its place on each axis, and the fill value. Each other file stays whole. The zarr reader now records the level and the checksum flag of each zstd codec. The bridge (`zarr_shard.c`) cuts each chunk from its image and codes it again through `zstd_libzstd_encode`. It then checks the chunk's CRC-32 and size. The ingest runs the bridge as each crystal checks, and a chunk that does not come back stops the ingest.

A store goes as one array with no bridge, as before, where one of its arrays has another codec, a checksum or inner shards. The organoid store on the Raspberry Pi 5, with the host build:

| what | bytes |
|---|---|
| the store's 56 files | 112,529,199 |
| its 50 zstd chunks | 112,500,084 |
| its 6 `zarr.json` files | 29,115 |
| the shard | 82,687,382 |
| its 10 crystals | 82,681,112 |
| its construction set | 6,197 |
| its head and tags | 73 |

Each of the 10 crystals has the bytes of its crystal in the entry before. Each one codes its image alone. Each codec at its strongest makes the shard larger:

| codec | bytes of the shard after it |
|---|---|
| brotli `-q 11 -w 24` | 82,687,526 |
| zstd `-19 --long=27` | 82,689,288 |
| xz `-9e` | 82,691,540 |
| bzip2 `-9` | 83,056,491 |

`arto -d` writes all 56 files back byte for byte, and so does the mount. Two ingests give the same shard. A flip of one bit fails both `arto -t` and `arto -d` at each of 5 places. The places are a crystal's head, two streams, the construction set and the end tag. The failed `-d` leaves no file behind.

`zarr_shard_check` passes 15 checks: edge chunks with the fill value, big-endian raw chunks, channels as images, names that are not chunks, and each refusal. The recheck passes, and each of its 28 FITS and TIFF files gives HEAD's output byte for byte.

Three runs of each:

| run | ms | max resident KB |
|---|---|---|
| ingest | 63,090, 63,340, 63,500 | 1,069,184 to 1,069,696 |
| `arto -d` | 31,290, 31,310, 31,360 | 804,352 to 804,864 |
| `arto -t` | 31,270, 31,310, 31,380 | 803,840 to 804,352 |

In the ingest, the chunks' zstd takes 4,829 to 4,874 ms of the write back. Next, levels 1 to 4 go as residuals against a downsample of the level above, with no lift. Status: built and measured.

## Each level of the organoid pyramid is a bilinear resample of the level above (R8)

The organoid store's levels do not halve the one above by one rule. On y they run 389, 194, 96, 47 and 23 pixels. A rule that resamples to any size thus has to make each level from the one above. Three rules, each in exact integers and rounded half up, made each level of each channel from the level above. Each residual is the level less the rule's level. kcr coded each one alone, once with no lift and once lifted over every floor.

The three rules:

- mean: the 2 x 2 mean of the level above, cut to the level's size, where the level is at most half the one above
- area: each pixel of the level above, by the overlap of its span with the pixel of the level
- linear: bilinear at the centers of the level's pixels, with the edge pixels kept

The residual of the linear rule is 0 or -1 at each pixel. A -1 falls only where the weighted sum lies at an exact half. The store's tool rounded such a half up at most pixels and down at the rest. On level 1 of channel 0 at t 0, it rounded 1,471 of 278,466 halves down. Round half to even matches fewer pixels. The rule thus keeps half up, and the residual codes the rest.

Channel 0, in bytes:

| level | crystal now | mean, order 0 | area, no lift | linear, no lift | linear, lifted |
|---|---|---|---|---|---|
| 1 | 7,001,343 | 4,685,959 | 3,048,357 | 15,796 | 27,427 |
| 2 | 1,550,222 | 1,417,728 | 916,083 | 747 | 865 |
| 3 | 331,000 | 266,041 | 131,734 | 6,192 | 9,059 |
| 4 | 75,850 | 44,303 | 25,343 | 2,737 | 5,558 |

Channel 1, in bytes:

| level | crystal now | linear, no lift | linear, lifted |
|---|---|---|---|
| 1 | 6,820,599 | 16,278 | 28,393 |
| 2 | 1,513,998 | 750 | 910 |
| 3 | 322,216 | 4,098 | 6,238 |
| 4 | 71,314 | 2,557 | 4,824 |

Levels 1 to 4 of both channels take 17,686,542 bytes as crystals and 49,155 bytes as linear residuals with no lift. A lift spreads a residual of a few -1s over every floor. With no lift, the coder reads each -1 in its neighbors' context. The run of `resid_code` on level 1's residual, both codes and its read, takes 3,280 ms and 132,096 KB at most on the Raspberry Pi 5.

A crystal of a residual names its rule and its reference crystal, and so the shard decodes the level above first. The next step builds that into the shard. Status: measured.

## A crystal head holds only the words that differ from its base (R8)

The head of a crystal had 14 words. Two of them, the chunks and the lane nodes, follow from the bits and the extent. The reader now derives them. A 13th word, the basis, names a rule of `codecs/pyramid` and the crystal of the shard that it reads. It is 0 until a residual level uses it.

The head now starts with a mask. The mask sets bit k where word k differs from the base, and always sets the bit of the bits word. A crystal file takes a base of all 0. In a shard, the first crystal takes the same base, and each later crystal takes the first one's words. A shard part thus writes little more than its extent where it differs, and its bits.

| file | head before | masked head |
|---|---|---|
| organoid store, a shard of 10 crystals | 82,155,626 bytes | 82,155,311 bytes |
| 26 tile-compressed FITS files and the Sentinel-2 COGs B05.tif and B8A.tif | 48,276,708 bytes | 48,276,652 bytes |

All 28 files pass `arto -t` and come back byte for byte, and so do the store's 56 files. On the shard, xz takes 82,159,448 bytes, zstd 82,157,205, bzip2 82,516,283 and brotli 82,155,452. Each is larger than the shard. The check scripts pass: ksg 2, ljpeg 67, pyramid 16, dicom_write 53, fits_read 288, tiff_bridge 275, tiff_shard 464, tiff_subfile 11 and zarr_shard 15. Status: built and measured.

## The floors of one tower can be the levels of the pyramid (R8)

A lift can split a lattice into any two sets of samples. Each step changes one set by a sum over the other. The step then inverts exactly, whatever the sets are. Here the low set is each level pixel's low tap of the linear rule. Every other sample is a high.

The floor of one level runs these steps:

1. Each high takes away the low sample of the pixel that owns it.
2. Each low adds `(sum + whole / 2) / whole`, rounded down. The sum adds each partner's difference times its weight in the linear rule. The low then holds the rule's value exactly, with one rounding, as the store's writer made it. Its coefficient is 1, and thus the step inverts.
3. The ties `r` are the store's level less the low band. They are 0 or -1, and step 2b measured them. The floor then holds the store's level exactly.
4. The highs then take refinements, each a lift among the highs alone. The low band stays the store's level.

The pyramid does not halve its levels: y runs 389, 194, 96, 47 and 23, and x runs 610, 305, 152, 76 and 38. Each low tap is still a distinct sample, and each partner is a high that no other pixel claims. A check of all 8 steps (`lift_partition.py`) shows this.

`pyr_tower.c`, on the bench, lifts 4 floors this way. Floor f splits the store's level f - 1. Each floor's three high bands, its ties and level 4 go to kcr's coder apart, each with a fresh model. A band takes the smaller of two codes: flat, or lifted by `tower_host_lift`. Two other codes give the baseline:

- tower: level 0 lifted over every floor and coded in one walk, as a crystal codes it on the host. The ties of step 2b follow.
- f53: 4 floors of the 5/3 on y and x alone, each band coded apart as above, then the ties of step 2b. It holds no level. It thus tests the split alone.

On every floor and mode, the low band equals `pyramid_level_made` at every pixel. The way back from the store's level, the ties and the bands gives the level above at every sample. The ties code to 15,796, 747, 6,192 and 2,737 bytes on channel 0, the bytes of step 2b.

The refinements, each a mode:

- second: a sample off on both axes takes away its two single-off neighbors. It then holds Haar's HH.
- mean: a single-off sample adds half its group's HH. It then holds the mean of two differences.
- slope: a single-off sample takes away the centered slope of the level below times its offset.
- interp: a partner takes away the level below, interpolated one-sided from its low to the next. Where the fraction is near 0, the low is near the low sample. The step is then the 5/3's predict. "interp, low" does so only where the fraction is under 1/4.
- diag: in a group whose two fractions are under 1/4, the double takes away both interpolations.
- hh5: in a group that drifts on one axis, HH takes back half the difference of the two row differences that flank it.

Levels 0 to 4 of channel 0, all 5 t and 76 z, in bytes:

| code | bytes | against step 2b |
|---|---|---|
| tower and ties (step 2b) | 32,933,004 | 0 |
| f53 and ties | 32,116,198 | 816,806 under |
| pyr, no refinement (mode 0) | 34,056,067 | 1,123,063 over |
| pyr, second and slope (1) | 35,207,578 | 2,274,574 over |
| pyr, second, mean and slope (2) | 32,510,211 | 422,793 under |
| pyr, second and mean (3) | 32,331,696 | 601,308 under |
| pyr, slope (4) | 34,234,082 | 1,301,078 over |
| pyr, second, mean and interp (5) | 32,374,355 | 558,649 under |
| pyr, interp (6) | 34,128,662 | 1,195,658 over |
| pyr, second, mean and interp, low (7) | 32,221,675 | 711,329 under |
| pyr, mode 7 with diag (8) | 32,238,062 | 694,942 under |
| pyr, second, hh5, mean and interp, low (9) | 32,559,873 | 373,131 under |

Channel 1, the same way:

| code | bytes | against step 2b |
|---|---|---|
| tower and ties (step 2b) | 32,110,653 | 0 |
| f53 and ties | 31,256,122 | 854,531 under |
| pyr, mode 3 | 31,431,962 | 678,691 under |
| pyr, mode 7 | 31,330,642 | 780,011 under |

On both channels, mode 7 takes 63,552,317 bytes, 1,491,340 under step 2b. Each level then decodes from the floors above it alone. Level 4 needs no floor of level 0. No crystal reads another crystal.

What the modes show:

- The centered slope makes every band larger. This refutes modes 1, 2 and 4.
- Floor 1 holds the cost. On x, 610 to 305 halves exactly, and thus every fraction there is 1/2. On y, the fraction drifts from 1/2 to 0 across the image. No group of floor 1 drifts on both axes. Mode 8 thus leaves floor 1 as mode 7 leaves it. This refutes mode 8.
- The diagonal band of floor 1 takes 9,820,847 bytes in mode 7, and the 5/3's takes 8,498,619. White noise of variance v gives 4v in a Haar HH, and about 2.25v in the 5/3's. The rule fixes the low band, and the rule's weights cover two samples. HH5 shapes HH as the 5/3's on y. Mean then carries the new HH into the x band, which grows by 231,831 bytes against 172,699 saved. This refutes mode 9.
- Mode 7 is 105,477 bytes over f53 on channel 0, and 74,520 over on channel 1.

f53 is also under the tower by 816,806 bytes on channel 0 and 854,531 on channel 1. The tower lifts z and t too, and it codes all floors in one walk with one model. Which of these costs the bytes is open. No other set tests it yet, and two channels of one store set no constant.

Status: measured. The shard does not hold pyramid floors yet. The coder that codes them is the host's, and not the device's strip coder of the crystals above.

## The lift on t and z helps on some sets and costs on others (R3)

On the organoid store, the 5/3 on y and x alone coded under the tower in one walk (above). `coder_split.c`, on the bench, splits the gap in two parts. It codes each set three ways with kcr's coder on the host:

- A: `tower_host_lift` over every floor, then one walk with one model, as a crystal codes it on the host.
- B: A's coefficients, each band of `kcr_context_bands` with a model of its own.
- C: the 5/3 on y and x alone, A's count of floors or fewer, each high band flat with a model of its own. The coarse floor goes through `tower_host_lift`.

A against B tests one model for all bands. B against C is the lift on t and z, with the layout of the floors.

| set | lanes (t, z, y, x) | A | B | C | C against A |
|---|---|---|---|---|---|
| organoid, level 0, channel 0 | 5, 76, 389, 610 | 32,907,532 | 32,897,031 | 32,089,005 | 818,527 under |
| sdss_cube | 10, 1, 800, 800 | 3,892,206 | 3,893,424 | 3,813,369 | 78,837 under |
| ccd_light | 2, 1, 4109, 4096 | 26,086,094 | 26,085,688 | 25,783,747 | 302,347 under |
| hst_acs | 8, 1, 4144, 2068 | 57,815,614 | 57,816,863 | 50,479,387 | 7,336,227 under |
| ct_torso | 1, 107, 512, 512 | 14,089,211 | 14,086,426 | 15,771,140 | 1,681,929 over |
| keck_lris | 4, 1, 2248, 2048 | 22,362,826 | 22,361,163 | 23,035,088 | 672,262 over |
| jwst_nircam | 12, 1, 2048, 2048 | 49,971,186 | 49,972,843 | 70,477,304 | 20,506,118 over |

A and B differ by 10,501 bytes at most. One model for all bands thus costs nothing. The lift on t and z holds the whole gap, and its sign depends on the set.

The 8 HST frames are separate exposures. The lift on t then mixes frames that share little, and C is 7,336,227 bytes under A. The JWST ramp reads the same pixels 12 times. Its lift on t takes most of each read away, and C is 20,506,118 bytes over A. The CT slices are near neighbors on z, and C is over there too.

No fixed choice of the axes is right for every set. An encoder can code a crystal both ways and keep the smaller, as the flat code keeps the smaller of two. That choice reads the file alone and sets no constant. On these 7 sets it gains 8,535,938 bytes, and it costs nothing where the lift wins. Status: measured. arto does not make this choice yet, and the head holds no word for it.

## arto loses on every image of an adversarial set (R6)

`gen_adverse.py` makes 13 images of 2048 x 2048 16-bit samples, each made to defeat a wavelet coder or to favor a byte coder. Fixed seeds make the same bytes on each run. The images and their SHA-256 sums are on the NAS (`orior_compression/corpus/adverse/generated`). `gray16_bench.py` writes each image as an uncompressed TIFF, 8,388,864 bytes. arto takes the TIFF, and its bridge writes it back. The other codecs take the samples. The bench holds each decode to the samples.

The arto column is the crystal and its construction set. The seal beside them (`.ksg`) is its own column. In bytes:

| image | arto | its seal | JPEG XL e9 | JPEG 2000 | JPEG-LS | HTJ2K | xz -9e | zstd -22 | bzip2 -9 | brotli 11 |
|---|---|---|---|---|---|---|---|---|---|---|
| noise16: uniform over 16 bits | 8,582,171 | 1,093,680 | 8,763,146 | 8,944,300 | refused | 8,967,203 | 8,389,344 | 8,389,072 | 8,426,412 | 8,388,881 |
| noise12: uniform over 12 bits | 6,479,843 | 824,304 | 6,558,848 | 6,753,206 | 6,731,688 | 6,870,415 | 6,634,616 | 7,181,943 | 6,397,111 | 6,355,435 |
| shifted: a smooth field times 16 | 2,045,094 | 259,120 | 546,246 | 2,066,682 | 3,221,077 | 2,495,467 | 1,494,892 | 1,909,220 | 1,687,097 | 1,742,360 |
| palette: a smooth field mapped onto 1,000 random values | 8,147,682 | 1,035,920 | 2,255,974 | 8,413,764 | 8,008,257 | 8,458,637 | 811,428 | 888,477 | 854,484 | 840,767 |
| labels: 600 Voronoi cells of random labels | 1,015,871 | 125,232 | 41,539 | 1,045,152 | 176,795 | 1,195,189 | 63,256 | 78,953 | 87,574 | 68,165 |
| tile: one 64 x 64 noise tile repeated | 8,453,443 | 1,073,712 | 521,877 | 8,865,552 | refused | 8,969,438 | 9,944 | 16,451 | 178,267 | 8,630 |
| checker: 0 and 65535 in a one-pixel checkerboard | 1,836,820 | 171,440 | 518 | 7,967 | 560,249 | 2,630,482 | 1,480 | 873 | 771 | 155 |
| constant: every sample 12345 | 431 | 208 | 304 | 196 | 683 | 8,878 | 1,472 | 861 | 473 | 139 |
| ramp: y + x | 8,864 | 976 | 639 | 33,012 | 563,175 | 64,632 | 9,128 | 10,474 | 100,781 | 10,068 |
| mask: 2 percent ones in clusters | 21,176 | 2,928 | 14,703 | 23,677 | 25,407 | 35,516 | 23,296 | 24,613 | 19,061 | 23,782 |
| swapped: a smooth field with its bytes swapped | 7,621,582 | 963,184 | 4,527,805 | 7,528,220 | 7,566,301 | 8,620,261 | 5,592,936 | 7,384,822 | 6,235,713 | 6,466,217 |
| impulse: 1 sample in 200 at 0 or 65535 | 1,881,058 | 237,712 | 1,449,954 | 2,002,083 | 4,051,141 | 2,904,657 | 4,871,112 | 6,680,493 | 5,449,602 | 5,978,794 |
| stripes: each row one random value | 2,207,939 | 280,272 | 33,330 | 1,870,182 | 563,543 | 3,026,194 | 8,040 | 16,261 | 18,179 | 11,061 |

All 13 TIFFs come back from arto byte for byte. On size, another codec is smaller than arto on all 13. CharLS refuses noise16 and tile: its output passes the buffer it sizes for it.

What the losses show:

- arto grows noise16. Its crystal is 193,563 bytes over the samples, and the seal adds 1,093,680. The bar that no crystal grows thus fails. The coder has no code that stores a lattice as it is.
- arto finds no repeat. A byte coder finds the tile, the stripes and the checkerboard by its matches. brotli codes each of them in under 11,100 bytes.
- arto reads no sparse histogram. On shifted, every sample's low 4 bits are 0, and JPEG XL takes a quarter of arto's bytes. On palette and labels, a byte coder or JPEG XL takes a tenth or less.
- The seal takes about an eighth of the samples' bytes wherever the crystal is large: 1,093,680 on 8,388,608 for noise16.

Status: measured. Each loss is a test of a change to the coder. arto has none of these changes yet.

## Mutated parents through arto with ASan and UBSan (R8)

`fuzz_arto.py` mutates 36 parent files and puts each mutant through arto built with ASan and UBSan (`arto_asan.sh`). The seeds are 8 TIFF, 8 FITS, 3 DNG, 3 DICOM files, 6 zips of one DICOM series, and 2 each of HDF5, npy, Parquet and PNG that arto refuses. Each seed gives itself and 40 mutants. The mutations:

- a cut end;
- bits flipped in the first 4,096 bytes, or anywhere;
- a field of 1, 2 or 4 bytes set to an edge value;
- bytes put in, or taken out;
- a run of zeros.

A seed fixes them, and thus each mutant comes back the same.

A mutant ends well in one of two ways. Either arto refuses it with an error, or arto takes it, `-t` passes and `-d` writes the mutant back byte for byte. Of 1,476 runs:

| end | runs |
|---|---|
| refused | 1,263 |
| taken, `-t` passes, back byte for byte | 189 |
| taken, no bridge for its parent (`-d` says so) | 6 |
| a zip of one DICOM series: the member comes back byte for byte | 7 |
| `-d` writes no parent | 11 |
| a sanitizer report, a signal, or past 120 s | 0 |
| a parent back with other bytes | 0 |

The 11 runs that write no parent are one DNG seed and 10 of its mutants. The file is raw.pixls.us's `Blackmagic_-_Micro_Cinema_Camera_-_12bit_(16:9).dng`. arto takes it, its own read back rebuilds the parent, and `-t` passes. Then `-d` refuses, and says that it did not write the parent.

The same bytes under the name `bm.dng` come back byte for byte, and under `x:y.dng` they fail. `entry_member_name_kept` (`engine_crystal.c`) refuses a member name with a colon in it, which keeps a name from a crystal under its folder on Windows. On Linux a colon is a plain character of a name. The ingest keeps the name, and the bridge refuses to write it. arto thus makes a crystal whose parent `-d` does not give back.

Status: measured. The colon is open: the ingest and the bridge do not agree on which names a parent may have.

## A name with a colon comes back, and Windows takes it as Cygwin does (R8)

The fuzzer above found a DNG whose name holds a colon. arto took it, and `-d` refused to write it back. `entry_member_name_kept` refused every colon, because on Windows a colon names a drive or a stream. On Linux a colon is a plain character of a name.

The crystal now holds each name as its source had it, and the file system of the bridge decides the rest. `engine_names.h` maps a name onto Windows as Cygwin and WSL do: each character that Windows refuses becomes U+F000 plus its value. Windows refuses a control byte, one of `<>:"|?*`, and a dot or a space that ends a part. A part of one dot stays. Cygwin, WSL and Git for Windows read each such name back as the crystal holds it. The Linux bridge and the mount write each name as it is.

`engine_names_check.sh` builds its check with the Windows map and without it:

- 11 named cases, among them the DNG's name, `C:file` and each of `<>"|?*`;
- each byte 1 to 127 in four places of a name.

With the map, each written name must hold no byte that Windows refuses. Cygwin's reverse must read it back to the crystal's bytes. Without the map, each name must stay as it is. Both builds pass 12 of 12. Two broken copies of the map each fail 3 checks: one leaves the colon alone, and one leaves a trailing dot alone.

On the Pi the DNG goes in under its own name and as `x:y.dng`. `-t` passes on both, and `-d` writes each back byte for byte under its name. The organoid store's 56 files come back byte for byte through the new code.

Status: measured on Linux. The check holds the Windows bridge's names to the map alone. A Windows host has not written one yet. On Windows, two names can name one file. They can differ in case alone, or by a character against its U+F000 form. arto does not check for either yet.

## The bytes of the device through the crossing (R3)

The device arto and the floors job move each byte between the host and the device through the crossing of the platform, the model of `deps/base/theory/crossing`. A crossing into the device copies its bytes into the staging region, and a grid then copies them on. Each block adds 1 to the arrival word, and the last block stores the epoch into the done word. The host waits for that word.

A crossing out runs the other way. Its done word holds the epoch only after each launch before it ended (`crossing_read`). Thus the job needs no mark of the driver to wait for its kernel.

A decode crosses in each floor's bytes of the plane alone, from the first strip's segment to the end of the last.

The crystals are the same byte for byte, and all six files give the roots of the entries above.

Every number below comes from the PC (Intel Core i7-5960X, 64 GB, RTX 3070). The seconds of an encode with its read back, the two builds one after the other on the same load:

| file | copy engines and marks | crossing |
|---|---|---|
| SDSS cube | 3.22 | 3.53 |
| JWST NIRCam | 26.57, 27.55 | 29.57, 30.90 |

Each crossing waits for its done word, and each round copies its bytes two times. JWST has 64 tiles of 12 planes, and each plane crosses about 10 spans each way.

Status: measured.

## On 16-bit photos the crystal wins 11 of 15, and the seal loses all 15 (R6)

The 16-bit gray set of imagecompression.info (`gray16bit.zip`) holds 15 photos. Among them are high-ISO noise, HDR, a Foveon sensor, a zone plate and a synthetic image. The set and its SHA-256 sums are on the NAS. `gray16_bench.py` puts each through arto as an uncompressed TIFF, and the other codecs take the samples, as for the generated set above. In bytes:

| image | TIFF | arto | its seal | JPEG XL e9 | JPEG-LS | JPEG 2000 | the smallest other |
|---|---|---|---|---|---|---|---|
| artificial | 12,583,168 | 3,004,422 | 383,056 | 1,788,717 | 3,089,654 | 3,140,008 | JPEG XL e9 1,788,717 |
| big building | 78,106,240 | 55,517,077 | 7,077,264 | 56,615,330 | 56,944,618 | 57,856,235 | JPEG XL e7 56,182,714 |
| big tree | 55,401,056 | 40,121,409 | 5,112,112 | 41,079,098 | 40,883,094 | 41,822,351 | JPEG XL e7 40,650,343 |
| bridge | 22,261,658 | 16,722,506 | 2,131,728 | 17,100,365 | 17,006,386 | 17,412,843 | JPEG XL e7 16,885,312 |
| cathedral | 12,032,256 | 8,629,619 | 1,109,552 | 8,756,088 | 8,764,998 | 8,997,357 | JPEG XL e7 8,681,500 |
| deer | 21,355,382 | 16,532,572 | 2,110,288 | 17,187,310 | 17,061,392 | 17,210,334 | JPEG XL e7 16,995,105 |
| fireworks | 14,752,000 | 7,816,454 | 998,032 | 7,287,500 | 7,581,315 | 8,155,119 | JPEG XL e7 7,220,853 |
| flower foveon | 6,858,688 | 4,137,589 | 523,280 | 4,304,921 | 4,258,621 | 4,311,742 | JPEG XL e7 4,246,610 |
| hdr | 12,583,168 | 7,726,394 | 980,752 | 8,035,889 | 7,888,111 | 8,048,764 | JPEG-LS 7,888,111 |
| leaves iso 1600 | 12,032,256 | 9,349,045 | 1,197,680 | 9,472,866 | 9,490,971 | 9,745,695 | JPEG XL e7 9,367,987 |
| leaves iso 200 | 12,032,256 | 8,836,557 | 1,134,128 | 8,869,667 | 9,011,753 | 9,219,698 | JPEG XL e7 8,800,956 |
| nightshot iso 100 | 14,752,000 | 8,950,769 | 1,139,408 | 9,282,696 | 9,127,107 | 9,317,982 | JPEG-LS 9,127,107 |
| nightshot iso 1600 | 14,752,000 | 10,906,566 | 1,394,928 | 11,210,057 | 11,089,723 | 11,366,805 | JPEG-LS 11,089,723 |
| spider web | 24,242,432 | 13,246,115 | 1,682,256 | 13,877,593 | 13,967,908 | 13,685,815 | JPEG XL e7 13,656,244 |
| zone plate | 12,000,256 | 10,145,454 | 1,293,616 | 8,360,296 | 11,992,412 | 10,192,795 | xz 4,413,036 |

All 15 TIFFs come back from arto byte for byte. The crystal and its construction set are smaller than every other codec on 11 photos. They lose on the synthetic image, the zone plate, fireworks and leaves iso 200. JPEG XL at effort 7 is smaller than at effort 9 on 11 of the 15. The table thus names e7 where it wins. In all, arto takes 221,642,548 bytes, JPEG XL e9 223,228,393, and the smallest other codec of each photo 216,994,318.

The seal adds 28,268,080 bytes, about an eighth of the crystals. With its seal, arto is smaller on no photo. The seal holds a leaf for each line feed or each 1,024 bytes of a file, and a crystal's bytes look random to it.

On the Pi, with the fuzzer on other cores, arto encodes the 15 in 346,242 ms and decodes them in 157,364 ms. JPEG XL takes 62,861 ms at effort 7 and 687,312 ms at effort 9, and JPEG-LS 6,181 ms.

Status: measured. The loss to the seal and the speed against JPEG XL e7 are open.

## Frames apart, or the whole tower: each crystal can keep the smaller (R3)

The entry on the lift on t and z above found its gain and its cost both large. `coder_split.c` now codes each lattice two more ways:

- D: each (y, x) frame lifted as a tower of its own, coded with a model and a range of its own. A crystal's planes code this way, and so D needs no change to the tower, the coder or the device. The listing would hand them an extent of `{t z, 1, y, x}` with `t z` planes.
- E: the same lift, with one model and one range over all the frames.

| set | A, the whole tower | C, y and x alone | D, frames apart | E, one model | the smaller of A and D |
|---|---|---|---|---|---|
| organoid level 0, channel 0 | 32,907,532 | 32,089,005 | 32,107,354 | 32,108,452 | D, 800,178 under A |
| sdss_cube | 3,892,206 | 3,813,369 | 3,810,846 | 3,813,135 | D, 81,360 under A |
| ct_torso | 14,089,211 | 15,771,140 | 15,844,177 | 15,806,971 | A |
| keck_lris | 22,362,826 | 23,035,088 | 23,038,527 | 23,066,660 | A |
| jwst_nircam | 49,971,186 | 70,477,304 | 70,951,418 | 71,224,127 | A |
| ccd_light | 26,086,094 | 25,783,747 | 25,769,191 | 25,797,390 | D, 316,903 under A |
| hst_acs | 57,815,614 | 50,479,387 | 50,289,517 | 50,404,526 | D, 7,526,097 under A |
| emri_small.dcm | 33,440 | 34,725 | 35,362 | 34,394 | A |
| eCT_Supplemental.dcm | 114,310 | 94,868 | 96,137 | 95,778 | D, 18,173 under A |
| OBXXXX1A_2frame.dcm | 103,154 | 67,790 | 66,868 | 66,979 | D, 36,286 under A |
| US-MONO2-8-8x-execho.dcm | 71,730 | 72,378 | 71,944 | 71,025 | A |
| GE_DLX-8-MONO2-Multiframe.dcm | 4,246,233 | 4,374,956 | 4,380,637 | 4,371,481 | A |
| MR-MONO2-8-16x-heart.dcm | 382,916 | 404,803 | 405,721 | 402,989 | A |
| NM-MONO2-16-13x-heart.dcm | 12,025 | 12,206 | 12,647 | 12,012 | A |

D comes within 474,114 bytes of C on every set, and under it on 5. A crystal that keeps the smaller of A and D gains 8,778,997 bytes on these 14 sets. E against D moves by at most 272,709 bytes, and it is larger on the 4 largest sets. One model over frames apart thus earns no change to the coder.

The DICOM files here are the multi-frame files of the entry on bare DICOM files. A reader that puts every frame on z makes four of them larger. The first frame alone gave less, with the other frames in the construction set. With the smaller of A and D, two stay larger: MR-MONO2-8-16x-heart (382,916 against 322,525) and OBXXXX1A_2frame (66,868 against 57,935). The construction set's byte coder thus beats the tower on their frames.

Status: measured. The choice is not in arto. The read of every frame waits on the coder, and so it is not in arto either.

## Where uniform noise grows: the lift, then the coder (R6)

`floors_probe.c` lifts a lattice through the host tower over 0 to 6 floors (`tower_host_lift_by`), and codes each in one walk with one model. In bytes:

| image | samples | 0 floors | 1 floor | 6 floors |
|---|---|---|---|---|
| noise16 | 8,388,608 | 8,443,556 | 8,597,694 | 8,605,962 |
| noise12 | 8,388,608 | 6,344,799 | 6,488,192 | 6,497,613 |
| shifted | 8,388,608 | 7,150,137 | 3,342,271 | 2,068,738 |
| ramp | 8,388,608 | 6,866,805 | 1,766,428 | 10,816 |
| nightshot iso 1600 | 14,751,744 | 11,929,225 | 11,165,249 | 10,964,661 |
| flower foveon | 6,858,432 | 5,468,943 | 4,498,398 | 4,170,314 |
| big tree | 55,400,800 | 47,473,601 | 41,830,101 | 40,437,984 |

On the photos each floor takes bytes away. On uniform noise each floor adds bytes: the lift of noise16 costs 162,406 over no lift. Without its lift, noise12 codes in 6,344,799 bytes, under brotli's 6,355,435, the smallest of the generated set's table. Without its lift, noise16 still codes 54,948 bytes over its samples.

An adaptive model pays this on values that it cannot predict. A count of floors that each crystal chooses takes away the first cost. Only a crystal that stores its samples as they are takes away the second.

Two other tests of the generated set:

- Every sample of shifted is a multiple of 16. Divided by 16 first, it codes in 570,091 bytes at 6 floors, against 2,068,738. JPEG XL e9 takes 546,246.
- Each value of palette and of labels mapped to its rank among the values gives 5,097,182 and 535,284 bytes, against 8,193,245 and 1,030,736. xz takes 811,428 and 63,256. The byte coders find runs of equal values, which the tower does not model. The ranks alone thus do not close the gap.

Status: measured. A count of floors for each crystal, a stored crystal and a common factor are not in arto.

## Three OME-Zarr pyramids of the IDR, and no bridge for any of them (R8)

`fetch_ngff.py`, on the bench, copies an OME-Zarr image of zarr v2 from the IDR file for file. The sample list is the IDR's OME-NGFF page. The fetch keeps each store's own bytes, and a chunk that the store does not hold stays out of the copy. Three of four stores came whole. The fourth, `idr0001A/2551`, is a plate: its top group has no `multiscales`, and the fetch stopped there. Each store's chunks are blosc with lz4 and a byte shuffle.

| store | axes | levels | bytes on the disk | what arto did |
|---|---|---|---|---|
| idr0101A/13457539 (v0.4) | t 18, c 6, z 11, y 189, x 190 | 2 | 30,376,121 | a crystal of channel 0 of level 0, 2,312,709 bytes; `-d` refuses |
| idr0054A/5025553 (v0.4) | c 27, y 2500, x 2500, uint8 | 5 | 142,113,120 | a crystal of channel 0 of level 0, 4,628,365 bytes; `-d` refuses |
| v0.2/6001240 | t 1, c 2, z 236, y 275, x 271 | 3 | 45,283,230 | refused: the store names no axes |

Three gaps cause these ends:

- The store walk (`entry_zarr_node`, `engine_zarr.c`) takes a node by its `zarr.json`, which zarr v3 writes. A zarr v2 store holds `.zgroup` and `.zarray`, and so the walk finds no image in it. The engine then takes the store as one array, a crystal of its first channel, and that crystal has no bridge.
- The shard's writer (`zarr_shard.c`) writes a chunk back raw or as zstd. A chunk of blosc with lz4 has no writer yet. An lz4 block is its sequences written in turn, and so the parse that the read records gives the block back byte for byte.
- OME-NGFF 0.1 and 0.2 name no axes. Their arrays are all 5-dimensional, in the order (t, c, z, y, x). The axes field came in 0.3. The engine can thus take the axes from the store's version.

`-d` on the two crystals says that the parent "has no shape". A crystal whose parent has no bridge should say so in those words.

Status: measured. Each gap is open.

## The platform's read past the cache, first run on Linux (R8)

The device session put each of the engine's reads of a file through one call of the platform, `platform_file_read_uncached`, in 171a260ef. On POSIX it opens the file with O_DIRECT. Its first run on Linux was on the Pi. A build from before it and a build of it each took the same sources in folders of their own:

- `Blackmagic_(16:9).dng` and `café.fits`;
- two Keck FITS files of 9,221,760 bytes;
- three DICOM files of 1,934, 84,256 and 527,370 bytes, whose ends fall off the alignment of O_DIRECT;
- the organoid store of 56 files.

Each crystal, construction set and seal of the two builds is the same byte for byte. Each parent comes back byte for byte through `-t` and `-d`. Both builds refuse two TIFFs of GDAL's tests at the same site: one cut short, one of complex samples. Each check script of the format readers passes.

Status: measured.

## Frames apart and a common factor, run in arto itself (R3)

The two entries above measured frames apart and a common factor in the harness. Here both run in arto, and `-t` checks every crystal against its seal.

Frames apart is a switch of the build, `ENTRY_FRAMES_APART`, in a worktree of the bench. The listing then hands the tower an extent of `{t z, 1, y, x}`, and the crystal's head holds that extent. One build of each side took the 14 sets of the entry on frames apart:

| set | samples | the whole tower | frames apart | the smaller |
|---|---|---|---|---|
| hst_acs | 137,116,672 | 57,355,541 | 50,036,801 | apart, 7,318,740 under |
| organoid level 0, channel 0 | 180,340,400 | 32,681,944 | 32,064,956 | apart, 616,988 under |
| ccd_light | 67,321,856 | 25,870,660 | 25,566,968 | apart, 303,692 under |
| sdss_cube | 12,800,000 | 3,875,944 | 3,801,764 | apart, 74,180 under |
| OBXXXX1A_2frame | 1,920,000 | 102,899 | 67,443 | apart, 35,456 under |
| eCT_Supplemental | 1,048,576 | 114,647 | 96,523 | apart, 18,124 under |
| jwst_nircam | 100,663,296 | 49,404,669 | 70,524,069 | whole |
| ct_torso | 56,098,816 | 13,963,632 | 15,800,752 | whole |
| keck_lris | 36,831,232 | 22,451,528 | 23,120,564 | whole |
| GE_DLX-8-MONO2-Multiframe | 29,360,128 | 4,214,468 | 4,371,536 | whole |
| MR-MONO2-8-16x-heart | 2,097,152 | 380,868 | 404,380 | whole |
| US-MONO2-8-8x-execho | 245,760 | 71,702 | 71,938 | whole |
| emri_small | 81,920 | 33,517 | 35,485 | whole |
| NM-MONO2-16-13x-heart | 106,496 | 12,121 | 12,785 | whole |

The whole tower takes 210,534,140 bytes, and frames apart takes 225,975,964. The smaller of each pair takes 202,166,960, a gain of 8,367,180 bytes. The harness gave 8,778,997 on the same sets. Apart wins on the same 6 sets in both. Every crystal of both builds passes `-t`.

Two checks hold the run to account:

- A second run of the whole build gave all 14 crystals again, byte for byte. A rebuild replaced the first run's binary while that run went on. The second run used a saved copy.
- The whole build refuses a crystal of frames apart at `-t`, at site 363. A crystal thus cannot pass through a reader of the other layout.

The common factor ran through arto's main build, with no change to the engine. `common_factor.py`, on the bench, finds each stack's least sample m and the greatest common divisor g of (v - m) over its samples. It writes the stack of q = (v - m) / g, and it holds m + g q to each sample. arto then takes that stack. Three sets have a factor g over 1:

| set | m | g | crystal | crystal of q |
|---|---|---|---|---|
| gen_checker | 0 | 65,535 | 1,836,644 | 870 |
| gen_shifted | 0 | 16 | 2,044,920 | 560,912 |
| MR-MONO2-8-16x-heart | 0 | 4 | 380,868 | 201,203 |

On 16 other sets m is over 0 and g is 1. Their crystals of q change by 0 to 8 bytes. The offset alone thus gains nothing worth a change. The crystals of q do not hold m and g, and a crystal of the change would add two words to its head. Every crystal of q passes `-t`.

The MR heart set now takes 201,203 bytes, under the 322,525 of the construction set's byte coder on its frames. Its 4 is the step of its samples, which the tower did not see.

Status: measured. Neither choice is in arto's main build. The count of floors and a stored crystal are still to run.

## The zarr v2 bridge: blosc and LZ4 come back byte for byte, and arto loses on size (R8)

The entry on the three IDR pyramids found three gaps. The sources for the fix are the zarr v2 spec, the Blosc1 chunk format, the LZ4 block format and OME-NGFF 0.1 and 0.4. The reference code is c-blosc 1.17 and 1.21.5, and LZ4 1.9.3, 1.9.4 and 1.10.0. Four changes close the gaps:

- `entry_zarr_node` takes a folder with `.zarray` as an array and one with `.zgroup` as a group.
- `entry_ome` gives an image of OME-NGFF 0.1 or 0.2 the axes (t, c, z, y, x), because those versions name none.
- `blosc_parse` records a Blosc1 chunk of LZ4 streams, and `blosc_replay` writes the chunk again from its data and that record.
- `lz4_block_fast` is LZ4's fast compressor, as c-blosc calls it for each stream. It starts from an empty table and uses the acceleration of 10 less the chunk's level.

A stream that `lz4_block_fast` writes again costs 8 bytes in the record, its size and its acceleration. A stream that it does not write again keeps its sequences (`lz4_block_parse`), and an lz4hc stream always does. A chunk that Blosc copied whole costs its 16-byte header.

Three checks hold the work. Each takes its expected bytes from outside the tree:

| check | source of the expected bytes | checks | failed |
|---|---|---|---|
| `lz4_fast_check` | liblz4 1.10.0, 20 inputs at 11 accelerations | 1,489 | 0 |
| `blosc_replay_check` | libblosc 1.21.5, 720 chunks | 5,041 | 0 |
| `engine_zarr_check` | zarr-python 2.18.7 and c-blosc 1.21.6, 15 stores | 58 | 0 |

The Blosc check holds each lz4 chunk's record to the size that c-blosc's own walk gives, with no stream's sequences. All 360 lz4 chunks meet it. `lz4_block_fast` thus writes again every LZ4 stream that c-blosc wrote in them.

Each check met mutants of the code it tests:

- LZ4: a skip trigger of 5 fails 49 checks, a catch-up that stops a byte early fails 7, and a hash of 12 bits fails 20.
- LZ4's two distance tests, `>=` made `>`, at first passed every check. No vector put a match at the greatest distance, 65,535 bytes. Four vectors now do, and each mutant fails 10 checks.
- Blosc: a parse that holds a copied chunk to the rule of its blocks fails 168 checks. A forward byte shuffle that drops its lane fails 144. A bit shuffle with no transpose fails 144, and a record with acceleration 1 for every level fails 134.
- Blosc: a parse that never tries `lz4_block_fast` at first passed every check. Its records grew from 3,227,554 bytes to 6,756,340. The size test above came from it, and the mutant now fails 264 checks.
- The store check: an `entry_ome` with no implied axes fails 4 checks on the OME-NGFF 0.1 store.

Two faults of the first build came out on the way:

- arto refused idr0054A at site 415 of `zarr_shard.c`. Blosc keeps a chunk that it cannot shrink as a copy, with no blocks. The parse put such a chunk under the rule that its blocks cover the chunk. A copied chunk now skips that rule, and its header still holds it to 16 bytes more than its data.
- A check that one bit of the data, changed, gives another chunk failed 84 times on lz4hc chunks of zeros. A replay copies each match from the bytes it wrote, and so it never reads a byte under a match. The check now inverts every byte, because every LZ4 block opens with a literal.

The three IDR stores now come back byte for byte. The tar of each store is the files in name order:

| store | on the disk | shard | construction set | files back | ingest | xz -9e | zstd -19 --long | brotli 11 |
|---|---|---|---|---|---|---|---|---|
| idr0101A/13457539 | 30,376,121 | 16,654,282 | 43,162 | 2,380 | 33,734 ms | 12,638,404 | 12,734,343 | 12,183,890 |
| v0.2/6001240 | 45,283,230 | 34,361,033 | 32,504 | 1,421 | 44,464 ms | 35,111,228 | 36,424,757 | 34,139,724 |
| idr0054A/5025553 | 142,113,120 | 183,182,012 | 26,694 | 439 | 209,687 ms | 107,827,176 | 109,880,384 | 105,328,246 |

On v0.2/6001240 the shard is under xz and zstd, and brotli takes 221,309 bytes less. On idr0101A all three general coders beat the shard, brotli by 4,470,392 bytes. On idr0054A the shard is 41,068,892 bytes larger than the store. Its 27 channels are u1, and on level 0 they take:

| | bytes |
|---|---|
| arto's crystals | 136,218,101 |
| the store's blosc chunks | 106,073,692 |
| xz -9 on each channel's samples | 67,300,588 |

The crystal is under xz on 2 channels of 27, the two with the fewest zeros. On channel 14, 948 of each 1,000 samples are 0, and its crystal takes 3,704,343 bytes against 419,616 of xz. Its zeros lie in runs of 19 on average, and its other values are mostly 178 and 255. Each channel thus holds a few levels with steps between them. The lift spreads each step over its floors, where a byte coder sees a few symbols. This is the gap of palette and labels in the entry on uniform noise, now on a real store.

The noise store of `engine_zarr_check` also loses: its crystal takes 8,603 bytes for 8,192 bytes of samples.

Status: built and measured. Every file of the three stores comes back. On idr0054A, arto loses to the store itself and to every general coder. The coder change for steps and runs is open.

## Zeros, runs and steps on idr0054A: where the tower overpays (R6)

The zarr v2 entry above found arto's crystals of idr0054A over xz on 25 channels of 27. Three experiments on the bench look for the cause on level 0, whose channels are u1 at 2500 x 2500. Each takes a form of a channel's samples and codes each of its streams on its own.

The first experiment says where the zeros lie in four ways, each through xz -9:

- runs: the lengths of the zero and nonzero runs in turn along the raster;
- pinned: each zero run as its first address less the end of the last run, and its length;
- rows: each zero run as its row, first x and length, in 16-bit words with no deltas;
- bitmap: one bit for each sample.

| channel | zeros of 1,000 | runs | pinned | rows | bitmap | values left | bitmap and values | xz whole | crystal |
|---|---|---|---|---|---|---|---|---|---|
| c14 | 948 | 255,388 | 255,388 | 564,880 | 249,900 | 118,284 | 368,184 | 419,616 | 3,704,343 |
| c5 | 871 | 457,360 | 457,360 | 978,624 | 417,300 | 448,360 | 865,660 | 949,168 | 4,461,823 |
| c0 | 475 | 654,612 | 654,440 | 1,110,832 | 611,044 | 2,477,016 | 3,088,060 | 3,110,116 | 4,628,287 |
| c13 | 14 | 47,764 | 47,764 | 69,340 | 55,244 | 5,573,764 | 5,621,528 | 5,615,824 | 5,575,227 |

Runs and pinned addresses come out within 172 bytes of each other. An address less the last run's end is a run length, and so the two forms hold the same numbers. Pins with no deltas cost twice as much. The bitmap is the smallest on the three sparse channels, and runs on the dense one.

The second experiment pins every run of one value, of any value, at a least length L. Each pin is its start less the last pin's end, its length less L and its value. Against xz, the pins and the samples left gain at most 2,944 bytes, on c14 at L 4. On c5 and c0 they lose or gain under 600 bytes. The xz coder codes a long run as one match, and a match costs about as much as a pin.

The same pins against arto's own coder keep the lattice whole. A line from the sample before each pinned run to the sample after it in its row fills the run. The pins put the run back. Every lattice passes `-t`. Crystal and pins together take:

| channel | no pins | L 4 | L 16 | L 64 |
|---|---|---|---|---|
| c14 | 3,704,436 | 3,354,276 | 4,318,988 | 4,306,936 |
| c5 | 4,461,916 | 4,454,144 | 4,980,164 | 4,657,112 |
| c0 | 4,628,364 | 4,856,828 | 4,729,604 | 4,638,052 |
| c13 | 5,575,320 | 5,593,704 | 5,576,620 | 5,575,320 |

Most pins cost bytes, and long runs cost the most. A run of one value is the cheapest thing that the tower codes, because gen_constant takes 254 bytes for 4,194,304 samples. The fill makes the run a ramp, which the tower must code, and the steps at its ends stay. The tower thus overpays at the steps between levels, and not along the runs.

The third experiment codes all 27 channels in each form. Each stream goes through the least of xz -9, zstd -19 and deflate 9:

| channel | zeros of 1,000 | crystal | whole | bitmap and values | the least |
|---|---|---|---|---|---|
| c0 | 475 | 4,628,287 | 3,110,116 | 3,088,060 | split |
| c1 | 444 | 5,047,427 | 3,330,696 | 3,299,580 | split |
| c2 | 767 | 4,930,807 | 1,575,284 | 1,445,069 | split |
| c3 | 462 | 5,780,891 | 3,275,550 | 3,213,604 | split |
| c4 | 689 | 5,966,003 | 1,968,330 | 1,822,734 | split |
| c5 | 871 | 4,461,823 | 949,168 | 857,153 | split |
| c6 | 716 | 4,378,043 | 1,710,472 | 1,586,060 | split |
| c7 | 427 | 5,673,311 | 3,436,088 | 3,390,598 | split |
| c8 | 876 | 5,154,807 | 902,756 | 789,312 | split |
| c9 | 108 | 5,396,623 | 5,040,120 | 5,059,472 | whole |
| c10 | 845 | 5,486,119 | 1,069,832 | 932,264 | split |
| c11 | 640 | 5,329,299 | 2,291,148 | 2,182,531 | split |
| c12 | 881 | 5,045,807 | 846,892 | 739,725 | split |
| c13 | 14 | 5,575,227 | 5,615,824 | 5,629,008 | crystal |
| c14 | 948 | 3,704,343 | 419,616 | 349,429 | split |
| c15 | 58 | 5,197,519 | 5,089,276 | 5,102,316 | whole |
| c16 | 875 | 4,670,279 | 933,720 | 826,370 | split |
| c17 | 539 | 5,230,111 | 2,833,492 | 2,756,156 | split |
| c18 | 924 | 4,263,107 | 575,784 | 489,077 | split |
| c19 | 901 | 4,031,131 | 722,772 | 637,894 | split |
| c20 | 784 | 5,118,691 | 1,513,556 | 1,369,084 | split |
| c21 | 15 | 5,517,991 | 5,567,108 | 5,583,336 | crystal |
| c22 | 114 | 4,946,231 | 4,687,060 | 4,718,404 | whole |
| c23 | 745 | 5,574,271 | 1,746,133 | 1,614,340 | split |
| c24 | 107 | 4,877,207 | 4,668,568 | 4,700,060 | whole |
| c25 | 729 | 5,523,991 | 1,805,800 | 1,666,055 | split |
| c26 | 790 | 4,708,755 | 1,520,252 | 1,414,996 | split |

| form | bytes of 27 channels | channels where it is the least |
|---|---|---|
| arto's crystal | 136,218,101 | 2 |
| the channel whole | 67,205,413 | 4 |
| the bitmap and the values | 65,262,687 | 21 |
| pins of 4 or more and the samples left | 68,002,139 | 0 |
| the least form of each channel | 65,048,333 | |

The least form of each channel takes 71,169,768 bytes less than arto's crystals and 41,025,359 less than the store's blosc chunks. It takes 2,157,080 less than the best general coder on each channel whole. The crystal is the least on c13 and c21, the two with the fewest zeros. On 4 other dense channels a byte coder beats it, by 108,243 to 356,503 bytes. The order-1 entropy of the bitmap and values is 63,563,998 bytes, a floor for a coder with one byte of context. The kcr coder has not yet coded the bitmap and values.

The general coders are yardsticks alone. The crystal codes with kcr, and no general coder goes into it.

Status: measured. A crystal that keeps the least of these forms is not in arto. The next run puts the bitmap and values through kcr's range coder.

## HEAD against the 110 FITS files of 15 December (R3)

The question was whether the crystal grew after 15 December. On that day the 110 FITS files took 591,988,949 bytes of crystal and construction set. HEAD (f0f907f3c) coded each file again on the Raspberry Pi 5. The run used the host build with no budget.

| bytes | 15 December | HEAD |
|---|---|---|
| crystal and construction set | 591,988,949 | 573,291,134 |
| `.ksg` files beside them | none | 66,978,880 |

109 files fall, and none grows. idcompspec stays refused, and the other 109 come back byte for byte.

| file | 15 December | HEAD | `.ksg` |
|---|---|---|---|
| JWST nrca1 uncal | 45,561,862 | 43,841,658 | 5,599,856 |
| Keck LR.20051204.41155 | 4,920,842 | 4,759,374 | 607,088 |
| SDSS cube | 4,190,161 | 3,872,993 | 503,312 |

The larger numbers of 16 and 17 December came from the PC with `-M` set. Those runs coded each file in tiles, and so they are not whole crystals.

The `.ksg` files are the growth. The seal's nodes left the crystal on 17 December, and the `.ksg` beside each file now holds the seal. A `.ksg` leaf ends at a line feed or at 1,024 bytes. On the JWST ramp the `.ksg` takes 5,599,856 bytes. The crystal and set fell 1,720,204 bytes. Status: measured; the size of the `.ksg` is open.

## The device codes the floors of a batch of tiles in one launch (device)

The device arto codes a grid in batches of tiles (af60cc94d). The batch reads and lifts each of its tiles, and the heads of each code on the host's ring. Its planes then wait in slots on the persistent tier of the pool of the device. One launch codes the large floors of every slot of the batch. Each tile then seals, puts its crystal and begins its decode, and one more launch decodes the floors of them all. The tiles then go to the writer in the grid's order.

A batch takes tiles while two bounds hold. The host's budget of `-M` holds each tile of the batch at 8 bytes a lane. The device keeps room for a lift or a lower, at 12 bytes a lane, beside the slots.

The device's crystals are the host's byte for byte on all six files, and the roots are those of the entries above. The build with one launch for each plane writes the SDSS cube, B05 and B8A with other bytes than the host. Its crystals are larger by 9,401, 47,082 and 44,950 bytes.

Every number below comes from the PC (Intel Core i7-5960X, 64 GB, RTX 3070). The seconds of an encode with its read back, then of `arto -t`. The two device builds ran one after the other on the same load, and the host build ran after them:

| file | device, one launch a plane | device, a batch a launch | host |
|---|---|---|---|
| SDSS cube | 3.61, 1.84 | 2.86, 1.53 | 4.27, 2.07 |
| Keck LRIS | 3.43, 1.77 | 2.59, 1.84 | 4.46, 2.15 |
| HST ACS | 10.86, 5.12 | 8.13, 5.21 | 14.66, 7.03 |
| JWST NIRCam | 28.93, 12.86 | 21.53, 12.46 | 42.44, 18.79 |
| Sentinel-2 B05 | 37.89, 19.52 | 19.96, 12.05 | 28.57, 14.01 |
| Sentinel-2 B8A | 37.37, 19.15 | 20.17, 11.81 | 28.56, 14.13 |

Five general archivers at their strongest take each crystal: xz -9e, zstd --ultra -22 --long=27, brotli -q 11, bzip2 -9 and 7-Zip PPMd -mx=9. No archiver makes a crystal smaller. Brotli comes closest, and it adds 11 to 77 bytes.

Status: measured. `arto -t` reads a shard one crystal at a time, and its decode does not take batches yet.

## MMgr alone gives the cells of the device (device)

The engine no longer has a device pool of its own (21416a31b). The gate of the cell sort takes its cells from MMgr on the device, on the persistent tier. Each call that sizes a job's device room gives the sum of the bytes of its cells. That sum has no 2 MiB page in it, as MMgr puts each cell in the one pool of the device.

Arto does not use the device pool. Its crystals must not move. The device build gives the six roots of the entries above. Each crystal is the host's size to the byte:

| file | bytes | root |
|---|---|---|
| SDSS cube | 3,879,266 | 8ef4bc173294b223 |
| Keck LRIS | 4,764,993 | cc0f431b35d8b987 |
| HST ACS | 16,005,738 | 0e87a9668a138fe1 |
| JWST NIRCam | 44,026,069 | b26a05644d762d71 |
| Sentinel-2 B05 | 24,051,961 | e1cb07c0cd456f81 |
| Sentinel-2 B8A | 23,968,787 | af7ab73dc12c40f5 |

The sims kept the RTX 3070 near full load during the run. This entry gives no seconds. Status: measured for size; the seconds are open until the device is free.

## The types of the bridges leave the engine config (R3)

The readers of includes/formats and the codecs of includes/codecs took their types from the engine config, a layer above them. The program arto thus could not link a reader without the engine's headers. Four moves cut those types out word for word into headers of their own in includes/. The engine config includes each new header in its place, and so the engine's code does not change.

| commit | new header | its types |
|---|---|---|
| e0bfac493 | `includes/base/error_frame/error_frame.h`, `error_note.h` | the error codes, the module ids, the error frame and its checks, and the note |
| 519f01127 | `includes/base/ingest/ingest.h` | the decoders, the file's read and size, the extent, the array read and the side bytes |
| 71eb725ad | `includes/file_defs/krep/krep_sections.h` | the parent, the stream, the signum, the seal, the history and the bodies |
| c95940ad0 | `includes/record/record.h` | the program format of the record machine |

The fields of an IEEE double moved to `double_fields.h`, the one module that reads them. Each new header compiles alone, and so do the 23 headers that now include one in place of the engine config.

| | before, ed8211604 | after, c95940ad0 |
|---|---|---|
| lines of includes/ that include a file of src/cu/engine | 47 | 13 |
| files of includes/ that hold such a line | 45 | 12 |

Of the 13, krep_io.c reaches the coder and ksg reaches the hash. The codec move takes both. The other 10 lie in krs, the parsers and the platform's tessera run.

After each move the recheck passed. The checks are ksg 2, ljpeg 67, dicom_write 53, fits_read 288, tiff_bridge 275, tiff_shard 464 and tiff_subfile 11, with 0 failed. On each of its 28 files, HEAD gives main's crystal byte for byte, and each file comes back byte for byte from both builds. The store check passed 58 checks, and the shard check 15. The device build passed on 71eb725ad with the six roots unchanged. Status: built; the crystals do not change.

## The pyramid's rules become floors of the one tower (R8)

The rules of an image pyramid lay in `codecs/pyramid`, a second level-from-level format beside the tower. They now lie in the tower as `includes/file_defs/kcr/tower_level.h`, and the tree has no `codecs/pyramid` now. The rule numbers in a crystal's basis word stay as they were. `tower_level_made` gives a rule's level from the level above at every size, as `pyramid_level_made` did, from the same tap functions.

A floor of the tower can also carry a rule's level as its low band. The low of a pixel is its first tap on both axes, and every other sample is a high. A high takes away the low of the pixel that owns it. The low then adds the rule's sum of its taps' differences, rounded half up. The low's own weight in that sum is the whole only where every tap of weight belongs to that pixel alone. Only there does the low hold the rule's level, with a coefficient of 1, and only there does the floor invert.

A sample that two pixels weigh breaks the floor, and the lift refuses it. An earlier entry, "The floors of one tower can be the levels of the pyramid", ran this split for linear on one store.

`floor_rules.c`, on the bench, tested each rule on every pair of sizes from 2 samples up to 1,024. A pair assembles where no sample has weight in two pixels.

| rule | pairs | pairs that assemble | pairs that halve | pairs that halve and assemble |
|---|---|---|---|---|
| linear | 524,799 | 264,535 | 1,534 | 1,278 |
| area | 524,799 | 7,261 | 1,534 | 513 |
| mean | 524,799 | 262,144 | 1,534 | 1,023 |

A pair that halves takes s samples to s / 2, rounded down or up, as pyramid writers make their levels.

- Linear refuses 256 pairs that halve. Each one is an odd s with s mod 4 equal to 3, rounded up: 3 to 2, 7 to 4, 11 to 6 and on. The middle sample of each such pair has weight in two pixels.
- Area assembles where the target divides the source. Each pixel is then a k x k box mean, a rule apart from the 2 x 2 mean.
- Mean assembles on every pair that it takes.

On every pair that assembles with s at most 64, 2,431 planes in all, the low band equals the rule's level at every pixel. The lower gives back every sample. Not one sample differs. The run took 92 s on the Raspberry Pi 5.

`tower_level_check` holds the 16 checks of the pyramid's check and 6 more, and all 22 pass. For each rule and each pair up to 48 samples, the call agrees with the check's own reference by units on whether the floor assembles. Each floor that assembles up to 24 samples holds the level as its low band and lowers to its values. Two mutants show that the floor checks can fail. A lift with no half in its rounding fails 2 checks. A test of assembly that passes over a shared sample fails 4.

No crystal reads a level floor yet, and so no crystal changes. arto builds, and its check of 28 files gives main's crystals byte for byte. Status: built. The shard does not write level floors yet. The floor runs on the host, and the device can read the same tap functions.

## The device takes all of `-M`, and its tiles follow `-M` as the host's do (device)

The staging region of the device is now one line of 64 bytes. A crossing goes on the copy engines and not through the region. The device's pool is thus all of `-M`, and the device cuts a file into the tiles that the host cuts at the same `-M`.

At the same `-M` the two builds write the same crystal. At 50,327,272 bytes the device gives the host's six crystals byte for byte on the build of 7d3190f55. At 67,108,864 bytes the JWST ramp takes larger tiles on both builds. Each then writes 43,934,953 bytes, root 88fbddb7098247f4, and a construction set of 9,216 bytes:

| JWST NIRCam at `-M` | crystal and set | root |
|---|---|---|
| 50,327,272 | 44,026,069 | b26a05644d762d71 |
| 67,108,864, host | 43,934,953 | 88fbddb7098247f4 |
| 67,108,864, device | 43,934,953 | 88fbddb7098247f4 |

Each build reads the crystal of the other, and every root of its seal verifies. Status: measured. A comparison of the device with the host must give both builds the same `-M`.

## The crystal's bridges leave the engine (R3)

The user directed that arto stand alone, with no file of the engine in its build. The program arto linked eight files of src/cu/engine, and the engine calls the same files. Shared code belongs below both of them. This move thus puts the bridges in includes/compute/entry, and the engine includes them from there, as arto does.

| moved | to |
|---|---|
| `engine_{files,zarr,source,listing,seal,crystal,error,no_device}.c`, `engine_crystal.h`, `engine_names.h`, `engine_device.cu` | `includes/compute/entry/entry_*` |
| the records and calls of the bridges in `engine.h` | `includes/compute/entry/entry.h` |
| `compression_floors.{cu,h}` | `includes/codecs/kcr` |
| `obsignatio_hash.cu` | `includes/codecs/obsignatio` |
| `TowerEdge` | `includes/file_defs/kcr/tower_format.h` |
| the requests of the tower's device jobs | `includes/codecs/tower/tower_device.h` |
| `ENGINE_ERROR` | `includes/base/error_frame/error_frame.h` |

The files obsignatio_seal.cu and obsignatio_job.cu stay in the engine. They take their cells through the job cells of tessera, and arto links neither of them.

The measure counts the files under src/ that the compiler reads for arto and its bridges, from `cc -MM`.

| | main, 7d3190f55 | after |
|---|---|---|
| files under src/ that the build of arto reads | 16 | 0 |
| their bytes | 318,953 | 0 |

The first run of the measure on main hung at no load and gave no output. Two later runs finished in under 90 s each, with the counts above. The cause of the hang remains open.

The two checks that moved first kept their old climb to the top of the repository, five folders up. They wrote their output to the home folder, and the name check did not compile. Both now climb four folders, and the stray output no longer exists.

The recheck passed: ksg 2, ljpeg 67, dicom_write 53, fits_read 288, tiff_bridge 275, tiff_shard 464 and tiff_subfile 11, with 0 failed. On each of its 28 files, HEAD gives main's crystal byte for byte, and each file comes back byte for byte from both builds. The store check passed 58 checks, the name check 12 with each map, the level check 22 and the shard check 15. The CLI builds. The Pi has no nvcc, and so the device build waits on the device host. Status: built; the crystals do not change.

## The bridges' move broke the engine's build (R3)

The move of the bridges, 6f11a583f, passed every check on the Pi, and both builds of arto passed on the device. The engine's own build failed on the device, and the device session found it. The Pi has no nvcc, and I pushed with the engine unbuilt. That step skipped a check that the Pi could run.

| what broke | the cause | the fix, 88f548b35 |
|---|---|---|
| src/build_engine.sh stopped before it compiled | it read ENGINE_RECORD_LIMBS_MAX from engine_config_*.h, and c95940ad0 had moved the limit to includes/record/record.h | the engine's build and four example builds read record.h |
| engine_record, engine_report, engine_history and engine_residual | engine_internal.h had reached engine.h and the tower's header through engine_crystal.h, and entry_crystal.h includes neither | engine_internal.h includes both |
| three files of rmc and the cycle's route | ruleset_reader.h lacked VerbaLinea and PLATFORM_PATH_BYTES, which an engine header had brought | ruleset_reader.h includes platform.h |
| double_fields.cu | NULL came through engine.h until c95940ad0 | the file includes stddef.h |

The host pass of clang 23 parses the CUDA of a .cu with no toolkit (`-x cuda --cuda-host-only -nocudainc`). It checks the declarations alone, and the code of the device stays with nvcc. On the Pi it found the same 8 failures in the 92 files that src/build_engine.sh compiles, and no others. After 88f548b35 it passes all 92. Over the 30 .cu files of the three example folders it fails one file, slide_score.cu, which no build compiles and which lacks its own includes. The pass now runs before each push of a move (host_pass.sh).

Status: refuted, the claim that the Pi could not check the engine's build before a push.

## arto links no part of qry, and its crystals carry no seal file (R3)

The program arto linked qry's writer for one reason. The module krep wrote and read each k-file through qry. That path puts a file into a query run where one runs. arto never runs a query. Through that path, each crystal that arto wrote also took a .ksg seal beside it. The user decided earlier that arto writes no seal by default, and -s writes one.

The user chose two bodies for krep's store, picked at the link. The header krep_store.h names three calls: a write, a read and the test for a run. The body krep_disk.c keeps the files on the disk with no seal, and arto links it. The body qry_krep_store.c keeps the old route. The engine and the CLI link it, and thus they do not change.

The file map was the platform's own mmap under a name of qry. The user chose to rename it platform_file_mapped and move it into the platform, and 25 files took the new name.

| arto | main, 8bade0e50 | after |
|---|---|---|
| sources of qry and ksg that it links | 8 | 0 |
| symbols of qry_ or ksg_ in its binary | 24 | 0 |
| bytes of its binary | 733,488 | 730,784 |
| crystal bytes over the 28 files of the recheck | 48,546,400 | 48,546,400 |
| .ksg files that it writes for them | 56 | 0 |
| bytes of those seals | 6,197,120 | 0 |

The crystals do not change, and each of the 28 files comes back byte for byte. The seal took 6,197,120 bytes on 48,546,400 bytes of crystal. That is the price of a .ksg wherever -s asks for one.

The suite of the map, test_platform_posix, calls the pool of the CLI, and the Pi builds it only through the harness. The same map ran in each read of the recheck, since every crystal comes back through platform_file_mapped. The three files of Windows compile with the headers of MinGW and no error.

The recheck passed: ksg 2, ljpeg 67, dicom_write 53, fits_read 288, tiff_bridge 275, tiff_shard 464 and tiff_subfile 11, with 0 failed. The store check passed 58 checks, the name check 12 with each map, the level check 22 and the shard check 15. The CLI and kdecode build, and the host pass of clang passes all 92 files of the engine. Status: built; the crystals do not change.

## The seal writer leaves qry, and the platform keeps one write loop (R3)

The writer of the seal wrote each file through four calls of qry. Those calls were the platform's own writes under the names of qry. A program that sealed a file thus linked the run of qry. The user chose to move them into the platform as platform_file_made, put, durable, closed and placed.

The move showed two more loops of the same write. The static put behind platform_file_written had its own loop. The stream put of qry on Windows had a third. Both now call platform_file_put.

| | before | after |
|---|---|---|
| write loops in the platform for POSIX | 2 | 1 |
| write loops in the platform for Windows | 3 | 1 |
| files of the seal that include the header of qry | 3 | 0 |
| retry on EINTR in platform_file_written on POSIX | no | yes |

The size of one write call is a knob of each host. The sweep of the CLI times the writes and writes the fastest size into a header. The user chose the platform for the knob. The sweep now writes platform_host.h beside platform.h.

The ignore list named the old path of the header of the sweep, under src/. A header from a sweep was thus free to go into a commit. The list now names the new path.

The recheck passed, and its 28 crystals from arto match main. The suites test_sweep (28), test_settle (11), test_platform_posix (4) and test_ksg_seal (3) passed with 0 failed, each built by hand on the library of the CLI. So did the five suites of the writer of qry, three of the platform and test_file_paging. The files of Windows compile with the headers of MinGW and no error.

## arto writes a seal with -s, and the recheck's FITS set changes on every run (R3)

The program arto writes no seal by default. The user chose -s to write one, and arto then calls the writer of ksg itself. The sealed write of qry moved down into ksg as ksg_writing_whole. The write of qry with no run calls it, and the disk body of arto calls it too. A switch in krep_disk.c turns the seal on, and -s sets it.

| arto on the 28 files of the recheck | result |
|---|---|
| crystals of arto -s that equal the crystals of plain arto | 28 of 28 |
| seals that arto -s writes | 56 |
| of those, the seals equal to the seals of the ksg tool, byte for byte | 56 |
| of those, the seals that ksg check holds | 56 |
| seals that plain arto writes | 0 |
| bytes of crystal | 48,546,401 |
| bytes of seal | 6,197,280 |
| symbols of qry_ in arto | 0 |

The ksg tool seals a file on the disk through its own path, apart from ksg_writing. The two paths thus agree on each of the 56 seals.

The byte counts differ from the entry before, which gave 48,546,400 and 6,197,120. The code did not cause this. The recheck made its 26 FITS files anew on each run, and astropy writes the clock into the MTIME of each gzip tile. Two sets made two seconds apart differ in 5 files, and each of the 97 bytes that differ in gzip2_i32.fits is an MTIME byte. Each run compared HEAD and main on one set, and so each verdict holds. The counts of two runs do not compare.

The recheck now makes the set once and keeps it, with a sha256 of each file. A run stops where the kept set changed. The counts in this entry are on the kept set. The generator in the tree still writes the clock, and that find stays open.

The checks passed. The suites of ksg and of the writer of qry passed with 0 failed, and so did test_settle (11). The ksg check passed with the tool built with no file of qry. The CLI builds, the host pass passes 92 files, and the changed files compile for Windows with no error.

## includes/ reaches up into src/ no more (R3)

Three files under includes/ still read headers under src/. The user chose to move them to the layer that uses them.

The two readers of the rulesets, codegen_reader.cu and target_parse.cu, read the internal headers of the code generator. Only the engine, the sims and their checks build them. They moved into src/cu/transpiler/rmc beside those headers. Each build that read them from includes/text/parsers already read every .cu of rmc. The 39 such builds and two more drop the old path, and the sims name the new one.

The third file, form_text.c, is part of the writer of the machine file, a tool of the CLI. The question to the user named it a file of one check. That was wrong. Its sibling files reach the transpiler through the call headers under includes/, and form_text.c now does the same. The declaration of sass_constant_offset_read moved into the call header of the assembler. RUN_COUNT_PLACE moved into a new call header of the run channel.

| | before | after |
|---|---|---|
| files under includes/ that include a header under src/ | 3 | 0 |
| includes of src/ from those files | 5 | 0 |

The checks passed. The host pass of clang passes the 92 files of the engine, and the two moved files by name. The nine C files that include the changed headers compile.

## The device and the host on 2db38e202, and a lower of B8A that failed once (device)

Both builds of arto compile for Windows at 2db38e202, with the platform's new writes. They give the six roots of the entries above, and each crystal of the device is the host's byte for byte. No sim ran on the GPU in these runs.

Every number below comes from the PC (Intel Core i7-5960X, 64 GB, RTX 3070). The seconds of an encode with its read back, then of `arto -t`. Both builds ran at `-M 50327272`, the device first and the host after it:

| file | device | host |
|---|---|---|
| SDSS cube | 2.58, 1.43 | 3.47, 1.76 |
| Keck LRIS | 2.15, 1.46 | 3.95, 1.67 |
| HST ACS | 5.54, 4.07 | 12.18, 5.70 |
| JWST NIRCam | 16.61, 9.90 | 37.01, 18.28 |
| Sentinel-2 B05 | 16.00, 9.35 | 25.93, 11.97 |
| Sentinel-2 B8A | 14.85, 9.16 | 25.60, 14.23 |

At ae98bc97b both builds give the same six roots, and each crystal of the device is the host's byte for byte. With no `-s`, neither build writes a .ksg.

With `-s`, neither build writes a .ksg for the six files either, as arto writes each of them as a shard. The shard goes to the disk through `platform_file_written` and `platform_file_appended` in `krep_shard_begun` and `krep_shard_appended`. The switch of the seal is only in `krep_store_written`. A shard thus takes no seal. The crystal of the SDSS cube with `-s` equals the crystal with no `-s`.

One encode of B8A on the device failed in 29 runs of 6f11a583f, with "not compressed (error type 3, part 12, site 431)". Type 3 is ENGINE_ERROR_LOGIC. Site 431 is the check in `tower_lower_job` (ui/arto/arto_device.cu) that each rebuilt value fits in 16 bits. A full build of the engine shared the CPU with that run, and sims ran on the GPU. The other 28 runs gave root af7ab73dc12c40f5. Of those, 8 ran alone, 10 ran beside a loop of host arto, and 10 ran with each thread of the CPU busy.

The code rules out these causes:

- A crossing on the copy engines starts after each launch before it, and the host waits for its end.
- `platform_device_room_taken` clears each cell, and so the answer of the lower starts at 0.
- The decode on the device carries each lane of a plane in and out, the heads too.
- The ring of kcr gives a refused pop as ENGINE_ERROR_RESOURCE, and not as ENGINE_ERROR_LOGIC.
- One thread makes each call to the device, and the start of the device ends before the first job.
- The wait of a crossing has a bound of 3600 s.

The initcheck tool of compute-sanitizer finds no read of device memory before a write in a run of B8A. That run gives the same root. A run under racecheck takes about 20 GB of the host's memory and stops the host before its end. It gives no result.

Two causes stay open. The first is a gap in the order between the launches of the inverse tower and the narrow kernel. The second is another program that writes the build or the input files during a run. The narrow kernel can keep the first index and value outside 16 bits. A failure then compares with the lower of the host on the same coefficients.

Status: measured, the six files on both builds; open, the failure of B8A at site 431.

## The device loads a shard's grid in batches (device)

The device arto loads a shard's grid in batches of tiles (2cddc484d), as its encode codes them. Each tile of a batch reads its crystal, checks it against its seal, and begins its decode. One launch then decodes the large floors of every slot of the batch. Each tile then ends its decode, closes its seal check, and goes to the writer in the grid's order. The load of `-t`, `-d` and the mount takes this path.

A batch takes tiles while two bounds hold, as in the encode. The budget of `-M` holds each tile of the batch at 8 bytes a lane. The device keeps room for a lower, at 12 bytes a lane, beside the slots. The program arto gives the load its budget, and the host build keeps the load of one crystal at a time.

The device's crystals are the host's byte for byte on all six files, and the roots are those of the entries above. The device's `-d` writes the SDSS cube and B8A back byte for byte. The host's `arto -t` verifies the device's crystals.

Every number below comes from the PC (Intel Core i7-5960X, 64 GB, RTX 3070), with no sim on the GPU. The seconds of `arto -t` on the device at `-M 50327272`, one crystal at a time (ae98bc97b) and in batches:

| file | one at a time | in batches |
|---|---|---|
| SDSS cube | 1.21 | 1.01 |
| Keck LRIS | 1.67 | 0.98 |
| HST ACS | 4.76 | 2.31 |
| JWST NIRCam | 11.02 | 5.08 |
| Sentinel-2 B05 | 11.26 | 6.60 |
| Sentinel-2 B8A | 11.38 | 6.59 |

Status: measured. `arto -t` on the device decodes a grid in batches. A zarr shard still loads one image at a time.

## The device loads a zarr shard's images in batches (device)

The device arto loads the images of a zarr shard in batches (3219549cb), as it loads a grid's tiles. The images of a store differ in size. The call `krep_shard_part_head` thus reads the head of the next image alone, at most 150 bytes, and gives its lanes before its read. A batch takes the next image while the budget of `-M` holds it at 16 bytes a lane, beside the other images at 8 bytes a lane. The device must also keep room for its lower.

The sample is the organoid store of the cell tracking example (`organoid_001.ome.zarr`, the mini cut of Zenodo record 22078388). Arto does not cut a zarr image into tiles, and the read of level 0 takes a cell of 360,680,800 bytes. The store thus fails at `-M 50327272` and at `-M 1073741824` on both builds. These runs take `-M 2147483648`.

| | device | host |
|---|---|---|
| encode, s | 69.5 | 162.3 |
| bytes of the shard | 82,155,311 | 82,155,311 |
| root | aebe3cb879ade49a | aebe3cb879ade49a |
| `arto -t` of the device's shard, s | 27.3 to 28.4 | 65.2 |

The two shards are the same byte for byte. The device's `-d` writes the whole store back, and each file equals its source. The six files keep their roots.

The device build of 2cddc484d loads the same shard one image at a time. Its `arto -t` takes 31.0 s in two runs, and the build with batches takes 27.3 and 27.6 s on the same runs. The gain is small, as a budget of 2 GiB holds one or two of the large levels at a time.

Every number comes from the PC (Intel Core i7-5960X, 64 GB, RTX 3070), with no sim on the GPU.

Status: measured. On the device, `arto -t` decodes a grid and a zarr store in batches. The organoid store does not fit a budget under 2 GiB, as arto does not cut a zarr image into tiles.

## A shard takes its seal as krep writes it (R3)

The device session found that arto with `-s` wrote no seal for a shard. The library krep wrote a shard a part at a time straight to its path. The switch of the seal sat only in the write of a whole file. The engine wrote no seal for a shard either. The user chose a seal that grows with the shard, in arto and in the engine.

The library krep now asks the store whether it seals the path of a shard (`krep_store_sealed`). Where it does, `krep_shard_begun` opens one writer of the seal (`ksg_writing_opened`). Each part then goes through that writer, and the seal takes each line as the part passes. `krep_shard_ended` closes the writer, and the shard and its seal go into their places together. The program reads the shard no second time.

The end now takes whether the shard is whole. A shard that fails partway takes its file and its seal away beside their places. In arto the store seals with `-s` alone. In the engine it seals where no run holds the files.

| source | shard bytes | seal bytes | shard equals plain arto's | seal equals the tool's | ksg check |
|---|---|---|---|---|---|
| organoid_001_mini.ome.zarr | 82,155,311 | 10,444,744 | yes | yes | holds |
| B8A.tif, -M 50327272 | 23,968,787 | 3,051,304 | yes | yes | holds |
| B05.tif, -M 50327272 | 24,051,961 | 3,041,192 | yes | yes | holds |

Plain arto writes no seal for each of the three. A zarr store with one chunk cut to 100 bytes stops the shard partway. A trace of its file calls shows the shard and its seal made beside their places and then taken away. No file stays beside a place. The recheck gives 28 of 28 files. The 56 seals of the whole crystals equal those of the ksg tool, and each holds under ksg check.

Two failures on the way go into the record. The move of target_parse.cu into src/cu/transpiler/rmc (ce9b9695e) kept its climb to the tree at two folders. From rmc the climb takes four. Each read of a ruleset failed until the fix, and the host pass of clang could not see it. The construction set of the VHDL target found it.

A run of record_vhdl_test.sh on the Pi then started four runs of Yosys at once. They took about 6.1 GB of 8 GB, and the kernel stopped the processes of the desktop. The VHDL checks stay with the session that works through the tiers of memory.

## The catalog of noise categories in Lean (R6)

The function that strips the noise treats the noise of a set as one set N* of categories. For each category it asks whether its term can come out of the frames, and whether the bytes then fall. The catalog is that set, with each category in one row. A Lean project, deps/arto/theory/noise_catalog, now states it. The kernel checks each theorem, with no native step.

Each row names the law of a draw, its support and its memory. It also names the sums that read it, its strip and the shape of its term. Rows 1 to 30 are the rows of the noise vector integration table.

Eight rows come from the literature. They are random telegraph noise, the hits of cosmic rays, white frequency noise and a random walk drift. Speckle, Rician noise, periodic interference and Ω complete them. A term has one of four shapes: a page, a depth along one axis, a coordinate list, or a scalar for each frame. A drawn category has no term. Its draws are the floor.

| theorem | what it proves |
|---|---|
| `restore_strip`, `lane_restore_strip` | the strip of a term is a bijection, in the integers and in the 16-bit lane (C11) |
| `sieve_le`, `sieve_lt` | a sieve that keeps a strip only where the bytes fall never ends above the baseline |
| `rebuild`, `strip_leaves_drawn` | the strip of each list of rendered terms gives each pixel back 1:1. Where the terms are the true ones, the strip leaves the drawn field alone |
| `sq_sum`, `diff_sq`, `frame_diff`, `transfer_line` | the identities of C18, C17, C3 and C14 |
| `fano_thinned`, `crosstalk_*` | C16 and C20, with each quotient cleared |
| `pigeon`, `floor_frames` | C10: N frames of k-bit draws need N k bits in each lossless code |
| `rows_once`, `shape_iff_drawn`, `shot_drawn`, `fixed_strips`, `omega_last` | the catalog itself: each table row once, a shape exactly where a strip is, photon shot drawn, Ω last |

The catalog holds 38 categories. Of those, 16 have no term and 22 have one. No C code reads the catalog yet, and no set went through the sieve.

## The sift moves down to includes/ as an instrument (R6)

The sift finds a pattern by its anchors, and with no pattern it finds the period of a record. The program arto can use it to find structure in a set before the strip. The user called it an instrument. An instrument belongs under includes/, where arto may read it. The sift read only headers under includes/, and so it moves with no change to its code.

The 17 files of src/cu/engine/nbody/orior move to includes/sift. Its 11 test files move to utils/test/includes/sift, and its unit wrapper to utils/test/includes/unit/sift. A script rewrote each include that resolved to a moved file. Another script rewrote the paths in the build of CMake, the scripts of the benches and the engine, the docs and the workbooks. I read each count first.

The check of the arm families looked for two folders that no longer existed before this move. `check_arm_families.py` read src/engine/nbody/orior and src/engine/arithmetic/no_rounding, and so it could not pass. It now reads includes/sift and includes/base/exact_types/integers. It also takes the portable arm as scan.c and arm.c, and the device arm as each family's .cu. Both families now name the same 6 sets.

| check | result |
|---|---|
| the 7 sources of the sift, its 8 tests, 4 other users and 9 benches, compiled alone | 28 of 28 compile |
| the device scan and its unit wrapper, the host pass of clang | 2 of 2 pass |
| `check_arm_families.py` | both families name the same 6 sets |

Three builds fail on this Pi for causes outside the move, and they stay open. The shared library orior_host of CMake links the static MMgr, which is not position independent. The test programs of CMake link no source of the posix kernel. bench_sift.sh links no source of `arith_log2` and `arith_pow`.

## The instrument takes the name orior (R6)

The user named the folder of the sift orior, after its files. includes/sift is now includes/orior. Its tests are in utils/test/includes/orior, and its unit wrapper in utils/test/includes/unit/orior. The same checks pass: 28 of 28 files compile alone, the host pass of clang passes 2 of 2, and both arm families name the same 6 sets.

## The word web becomes a C instrument in includes/ (R6)

The word web joins the forms of a corpus by three types of edge. A concept edge joins two forms that share a concept key. A shape edge joins two forms that share a leading or a trailing run of four units. A context edge joins two forms of one group of at most 24 forms. The user called it a predictor of the grain of a corpus. The program arto can join the members of a set with it before the strip, as it joins the words of a language.

The first web is a Python program under utils/maint/data/salishan. The instrument is includes/word_web/word_web_corpus.c, in C with no C library. It sorts through the merge sort of MMgr, and it takes each cell from the pool of the platform. The caller gives the concept keys as ids. A run counts bytes for a file and characters of UTF-8 for a text.

The check joins the rows of each language of the Salishan extraction as word_web.py reads them. Each table that the C web writes equals the table of word_web.py byte for byte.

| check | result |
|---|---|
| the tables of the 27 languages against word_web.py, compared with cmp | 27 of 27 equal |
| the 15 cases that the corpus does not pin down: the unit of a byte, a group of 24 forms and of 25, a form twice, two shared keys, a leading run equal to a trailing run, three refusals | 15 of 15 hold |
| ASan and UBSan over the hand cases and the languages 2013_Nater, Lushootseed_northern and ICSNL56_DavisJ_2_final-1 | no report, 3 of 3 tables equal |

| build of the 27 webs | seconds | peak resident KB |
|---|---|---|
| word_web.py | 5.85 | 306,720 |
| the C web | 0.99 | 130,560 |

The largest language, 2013_Nater, makes 2,470,016 pairs before the count. The pairs and the room of their sort take 79,040,512 bytes. Each pair is a cell of 16 bytes, and a corpus of the size of a file set can pass the pool. A web of that size thus needs a count of the pairs of each group before it takes cells, and that count is open.

## The entropy history moves down to includes/ (R6)

The entropy history counts the flips of each bit of each voxel in windows of 11 transitions. It also counts the cloud, the product of the densities of each pair of windows. The count of the flips of a bit tells a drawn plane from a plane of structure. The cloud tells how long a voxel keeps its memory. The catalog of noise reads both. The user asked that each instrument that the engine shares move down to includes/ as the work reaches it.

src/cu/engine/analysis/entropy_history moves to includes/entropy_history, with its test and its unit wrapper beside the others of includes/. Its header took the error frame and the history from the engine's config. It now takes them from includes/base/error_frame and includes/file_defs/krep. Its body took its cells of the device through the list of tessera_job, and tessera leaves the tree. The body now takes them from the platform calls under that list, in the same order. It gives them back newest first, as the list did.

The host pass of clang-23 checks the 7 files that reach the history. Six of them pass: the history, its wrapper, its test, `engine_history.cu` and the two files of the sim knf_identity. The file `score_sample.cu` of the example of cell tracking fails on `engine_object_reserve`, which b587a2b66 took out of the engine before this move. That find stays open.

The history runs only on the device. The program arto on a host with no device thus needs a host body of the same counts. That body changes four builds, and it goes to the user first.

## The entropy history gets a host body (R6)

The user chose two bodies of entropy_history_project, with the link to pick one. The count of one voxel is now one function, entropy_history_voxel. The kernel of the device calls it, and so does the loop of the host. The check of a request, the close of a projection, the count of the windows and the report live in entropy_history.c. Every program of the history links that file, and then one body. A program with a device links entropy_history_device.cu, and arto on a host with no device links entropy_history_host.c.

The engine, the sims and the three examples take the .cu files of the folder by a glob, and so they get the device body. Each now also names entropy_history.c. The folder is in no list of portable folders, since a glob of its .c files would take both bodies.

The two tests share one case. It holds a seeded volume of 40 frames and 1,920 voxels, and the count of its history and its cloud flip by flip. The device test holds the device body to that count, and the host test holds the host body to it.

| check | result |
|---|---|
| the host test: the history and the cloud against the count of the host, the close, three refusals | 8 of 8 hold |
| the host test under ASan and UBSan of clang-23 | 8 of 8 hold, no report |
| the host pass of clang-23: the device body, its wrapper, the device test, engine_history.cu and the two files of the sim knf_identity | 6 of 6 pass |

The CRC of the history of the case is 0xc137c107099f7658, and the CRC of its cloud is 0xf4a83003356f58f0.

## Tessera and the seal move down to includes/ (R6)

The instruments of the noise catalog take their cells of the device through tessera's job interface. Those calls sat in src/cu/engine/runtime/daemon, and so each instrument under includes/ reached up into the engine for them. The user asked that tessera move down to includes/, with the instruments that need it. The caller of each instrument then hands it its resources.

The 28 files of tessera and its service move to includes/compute/tessera, and its tests to utils/test/includes/compute/tessera. The seal of src/cu/engine/runtime/obsignatio joins its hash in includes/codecs/obsignatio, with its tests beside the others of includes/. The builds of the engine, the sims and the examples drop the old folder of the seal. The folder of the codec now holds it. tessera.h and tessera_ledger.h took the engine's config. They now take the error frame, the krep types and the bound of a path from includes/.

The config had also given tessera the count of the set bits of a word. That count moves to includes/base/exact_types/integers/exact_word.h as exact_word_population. Its three callers take it from there, and the engine keeps no copy.

| check | result |
|---|---|
| the 24 C files of tessera, compiled alone from includes/compute/tessera | 24 of 24 compile |
| `includes/compute/tessera/build.sh` on the Pi, with no nvcc | tessera_run and tessera_daemon link and publish |
| the host pass of clang-23 over the 92 modules of the engine build | 92 of 92 pass |
| the host pass of tessera, the job interface, the seal, orior_scan, the entropy history and the 14 moved test and wrapper files | 20 of 21 pass |
| tools.c, the service of the CLI and of Linux, and the test of the service | all compile |

The failure of the 21 is `score_sample.cu`, on `engine_object_reserve`, which is still open from before.

## The noise detector moves down to includes/ (R6)

The noise catalog reads its measures through `noise_detector`: the flicker, the lines, the neighbors, the clips, the crosstalk, the charge, the structure and the halves. The detector sat in src/cu/engine/analysis, and arto cannot reach into the engine. The detector now lives in includes/noise_detector. Its paths test and its 12 unit wrappers mirror it under utils/test/includes.

The detector took three names from the engine's config. The error frame and the bound of a path now come from includes/. The axes of a volume are NOISE_DETECTOR_AXES, 3, its own count of depth, height and width. The clock of each summary line is platform_epoch_microseconds, which the engine's clock only wrapped.

| check | result |
|---|---|
| the host pass of clang-23 over the 92 modules of the engine build, the detector now among them from includes/ | 92 of 92 pass |
| the host pass of the 12 device files of the detector, its 12 wrappers, its paths test, four files of the noise sims and the driver of cell_tracking | 30 of 30 pass |
| `noise_detector_static.c`, compiled alone with every warning | compiles, no warning |
| `bash -n` over the seven edited build and test scripts | all parse |

## Arto cuts a zarr image into tiles (host)

Arto cuts a zarr image past the budget of `-M` into tiles (174624909), as it cuts a FITS or a TIFF image. Each chunk's record in the side bytes holds a fourth word for each axis, the size of a tile on it. The writer then fills each chunk from the tiles that meet it. It codes the chunk again when the last of them comes. `zarr_read` reads a box of an array, and the tile read is a box.

Three shapes of tile are in the build, chosen by `ENTRY_ZARR_TILE_SHAPE`:

- chunks: whole chunks, the inner axes first.
- slabs: a run on the first axis of the chunk that does not fit, as the largest divisor of the chunk's size that fits. The axes after it take the whole chunk, and the axes before it take one place.
- squares: a y and x square as `entry_tile_side` cuts a TIFF grid, with the axes above y whole.

A slab of a zstd chunk with no checksum is one run of the chunk's bytes, in order. Its chunk thus streams on both sides. The read keeps a zstd stream open on the chunk file from one slab to the next, with a window of 2 MiB and one block. The writer gives each slab to a stream of the libzstd replay, which keeps the window and eight blocks. The window moves down, and each index of the hash tables moves down by the same count. Each test of the search thus gives what it gives in one shot, and the frame is the same byte for byte.

A chunk of squares or of chunks holds its elements whole until its last tile.

The sample is the organoid store (`organoid_001.ome.zarr`). Level 0 is `[5,2,76,389,610]` of 16-bit elements, in chunks of `[1,1,76,389,610]` of 36,068,080 bytes. An image is one channel of one array, and so it holds five chunks.

| shape | `-M` | bytes of the shard | encode, s | `arto -t`, s | `arto -d`, s |
|---|---|---|---|---|---|
| whole images | 2 GiB | 82,155,354 | | 63.3 | |
| chunks | 50 MB, 128 MiB | fails: the tile of one chunk takes 36 MB | | | |
| chunks | 256 MiB | 79,357,843 | 136.9 | 57.7 | |
| chunks | 512 MiB | 79,470,214 | 104.7 | 48.2 | |
| slabs, whole chunk | 50 MB | fails: the whole chunk takes 36 MB | | | |
| slabs, whole chunk | 128 MiB | 79,137,928 | 117.7 | 49.0 | 47.6 |
| slabs, whole chunk | 256 MiB | 79,452,957 | 91.3 | 44.3 | 44.9 |
| squares | 50 MB, 128 MiB | fails: the whole chunk takes 36 MB | | | |
| squares | 256 MiB | 82,291,904 | 189.6 | 77.6 | 81.0 |
| slabs, streamed | 50 MB | 79,947,912 | 99.8 | 49.7 | 56.2 |

`-M` of 50 MB is 50,327,272 bytes. Each `-d` writes the whole store back, and each file equals its source. The build keeps streamed slabs, the one shape that fits 50 MB.

A slab cuts the image on z alone, and each tile holds whole planes. A square cuts y and x. The square shard is 2.9 percent larger than the slab shard at 50 MB. The slab shard at 50 MB is 2.7 percent smaller than the shard of whole images.

xz `-9e` gives 79,951,944 bytes from the slab shard at 50 MB, zstd `-19` gives 79,949,756 and bzip2 `-9` gives 80,303,348. Each is larger than the shard.

Every number comes from the PC (Intel Core i7-5960X, 64 GB).

Status: measured. A zarr store of large chunks compresses at 50 MB on the host.

## Arto cuts a zarr image into tiles (device)

The device arto takes the tiles of a zarr image in batches, as it takes a grid's tiles. A batch holds its tiles on the persistent tier. The cells of a streamed chunk last across many tiles. Taken during a batch, they lie above the batch's cells and pin a hole when the batch gives its cells back.

The cursor and the writer thus take a chunk's cells before the batch that reads the chunk's first tile. A batch ends before a tile that starts another streamed chunk. The streamed chunks also hold their part of the budget, as `zarr_shard_working` counts them.

| at `-M` 50 MB, streamed slabs | device | host |
|---|---|---|
| encode, s | 52.7 | 99.8 |
| `arto -t`, s | 26.5 | 49.7 |
| `arto -d`, s | 27.0 | 56.2 |
| bytes of the shard | 79,947,912 | 79,947,912 |
| root | 9da9e3e72908ad19 | 9da9e3e72908ad19 |

The two shards are the same byte for byte. The device's `-d` writes the whole store back, and each file equals its source. The most bytes that the program holds during the encode are about 17 MB. The six files keep their roots.

Every number comes from the PC (Intel Core i7-5960X, 64 GB, RTX 3070), with no sim on the GPU.

Status: measured. On the device, a zarr store of large chunks compresses and loads at 50 MB in half the time of the host.

## The caller hands the noise detector and the entropy history their owner (R6)

The user asked that the caller of each instrument hand it its resources. The noise detector named two owners of its own over 99 sites: the engine's at 41, 8 of them through its macro, and the program's at 58. The device projection of the entropy history named the engine's. Neither instrument now names an owner. Each call takes the owner of its cells from its caller, the form the word web already took.

Each request of the detector carries `place`: the set request and the request of a root box. Each call over one volume takes `place` before its error. So do the sample helpers, the static mask and the table opener. The ladder kept a local `place`, the place of a block along its voxel. It is now `block_place`, apart from the owner.

The request of the entropy history carries `place` too. Its host body takes no cell.

A tier of the pool is apart from its owner, since the pool only counts a cell to the owner at its place. One owner thus holds the persistent cells and the temporary cells of one call. The crystal reader takes each loaded volume for the program, and a set gives the volume back to it. The driver of cell_tracking thus passes the owner of the program. Each sim of noise and each test passes the owner of the program as well. The engine passes its own owner to the entropy history, as before.

| check | result |
|---|---|
| the host pass of clang-23 over the 92 modules of the engine build | 92 of 92 pass |
| the host pass of the detector, its wrappers, its paths test, the noise sims and the driver of cell_tracking | 31 of 31 pass |
| the host pass of the device body of the entropy history, engine_history.cu, the knf sim, its paths test and its wrapper | 6 of 6 pass |
| `entropy_history_host_test`, run on the Pi | 8 checks, 0 failed |
| `noise_detector_static.c` and `exact_counts_frames.c`, compiled alone with every warning | compile, no warning |

The scan of orior on the device keeps the owner of the engine for now. It is one arm of six, and each arm is a bare function pointer of one shape. A place for that arm alone would break the shape that the five host arms share.

## The caller hands the scan arms of orior their owner (R6)

The scan of orior has six arms: portable, AVX2, AVX-512, NEON, SVE and CUDA. Each is a bare function pointer of one shape, and the planner calls whichever the machine carries. The CUDA arm takes cells of the device pool, and it named the owner of the engine for them. The five host arms take no cell. The user chose one shape with an owner for all six, over a shape for the CUDA arm alone.

Each arm now takes `place` last. A host arm leaves it unread. The CUDA arm takes its cells for that owner and gives them back before it returns. The scan of the planner passes on the place that its caller gave. The request of a descent, OriorSteerDescent, carries `place`.

A zero is a real owner, the owner of exact_types, and the descent treats it as no default. Every caller thus names the owner. Each caller is a program or a part of one, and passes the owner of the program. They are the gate of the L* protocol, three benches, five test files of orior and the test of the gate.

| check | result |
|---|---|
| test_steer, test_adversarial and test_o2_spawn, built by hand on the Pi with the NEON arm | 0 failed in each |
| bench_steer_arms, built by hand on the Pi | links |
| the SVE arm, checked by clang-23 with SVE on | no error, no warning |
| the AVX2 and AVX-512 arms, checked by clang-23 for x86-64 against its own headers | no error, no warning |
| the host pass of clang-23 over the CUDA arm and its unit wrapper | 2 of 2 pass |
| the gate of the L* protocol, its test, bench_raster.c and bench_sigma.c, compiled alone | no error, no warning |
| `check_arm_families.py` | both families name the same 6 sets |

## The catalog of noise categories in C (R6)

The Lean catalog of the set N* had no C side, and no program could strip a term by it. The user chose a new instrument, includes/noise_catalog, beside the noise detector. The detector keeps its readers on the device. The catalog holds the table, the four shapes of a term, the strip, the restore and the sieve.

The table holds the 38 rows of Catalog.lean in the Lean's order. A row gives the law, the support, the memory, the reading, the strip, the shape and the name. The test prints each row in the Lean's own words. noise_catalog_check.py reads `catalog` and `names` from Catalog.lean and compares the two texts row for row. A change of one row in the printed table makes the check fail, and so the check can catch a row that differs.

A set is a field of 16-bit samples: frame, then row, then column. A page holds one value at each pixel. A depth holds one value at each index of one axis, in each frame. A coordinate holds points, and two points at one place add. A scalar holds one value in each frame. Along the frame axis a depth holds one value in each frame, as a scalar does, and the Lean's depth reads the same value there.

The strip and the restore share one walk, and only the sign differs. Each works modulo 65,536, as `lane_restore_strip` states. The walk refuses a term that names a point off the field, has no shape or holds no values. The field then keeps every sample.

The sieve takes one offer at a time, and the caller prices each offer with the terms that it kept before. No set went through the sieve yet. Arto's report mode comes next.

| check | result |
|---|---|
| the theorems of Catalog.lean on the C table: `rows_once`, `drawn_has_reading`, `fixed_strips`, `omega_last`, `shape_iff_drawn`, `shot_drawn`, `names_length` | 7 of 7 hold |
| the C table against Catalog.lean, by noise_catalog_check.py | 38 rows of each, 0 differ |
| the same check with one strip of row 18 changed in the printed table | 1 differs, and the check fails |
| `rebuild` for a page, a depth on each of the 3 axes, a scalar and a coordinate on 3 frames of 4 rows and 5 columns | 6 of 6 give each sample back |
| `deterministic_leaves_zero`, `coordinate_off` and the Lean's example of three terms on t + 3 y + 5 x | hold |
| `lane_restore_strip` at the wrap: 2 less 5 | 65,533, and the restore gives 2 |
| the refusals: a point off the field, no shape, no axis, no values, no field | 5 of 5 refuse, and the field keeps its samples |
| the sieve on Strip.lean's example, 100 and the offers 120, 90, 95 and 80 | ends at 80 and keeps [1, 3] |
| the test, built with `-Wall -Wextra` and with no C library | 28 of 28 pass, no warning |
| the same test under ASan and UBSan | 28 of 28 pass |

## arto -N: the sieve of N* over 14 sets (R6)

The user chose a report first, and so `arto -N <source>` writes no file. It reads the source as the compress reads it. The coder kcr prices the crystal of its samples, head and all, and that count starts the sieve. Four readers then offer a term each, in this order:

- the mean image, a page, for the dark current level, DSNU, a constant region and dim z correlation;
- the row bands, a depth along the rows;
- the column bands, a depth along the columns;
- the level of each frame, a scalar, for the bump of the whole sample, a drift and periodic interference.

Each reader reads the field as it stands, after the terms kept before it. Each term departs from the field's rounded mean, its level. The coder prices the term plus the level as a crystal of its own. That form holds rounded means, never below 0. The coder prices the rest as a crystal too. The offer is the two crystals plus the two bytes of the level.

The readers need no bound of their own. The 13 other categories with a term have no reader yet. Six strip by a table of scale, and seven are coordinates, which need a bound on a departure from the noise. Last, the run restores the kept terms, last first, and compares each sample with the source.

The sets are the stacks of the frames_apart entry, on the Raspberry Pi 5, with the host build.

| set | frames, rows, columns | kcr | terms kept | the sieve's end | under kcr by |
|---|---|---|---|---|---|
| jwst_nircam | 12, 2048, 2048 | 49,404,660 | the mean image, the row bands, the level of each frame | 36,784,328 | 12,620,332 |
| hst_acs | 8, 4144, 2068 | 57,355,532 | the level of each frame | 57,033,292 | 322,240 |
| ct_torso | 107, 512, 512 | 13,926,579 | the mean image, the level of each frame | 13,679,308 | 247,271 |
| ccd_light | 2, 4109, 4096 | 25,870,651 | the row bands, the level of each frame | 25,766,083 | 104,568 |
| sdss_cube | 10, 800, 800 | 3,875,935 | the level of each frame | 3,856,248 | 19,687 |
| OBXXXX1A_2frame | 2, 600, 800 | 102,890 | the row bands | 88,180 | 14,710 |
| US-MONO2-8-8x-execho | 8, 120, 128 | 71,477 | the level of each frame | 71,405 | 72 |
| organoid_l0c0 | 380, 389, 610 | 31,412,628 | none | 31,412,628 | 0 |
| keck_lris | 4, 2248, 2048 | 22,451,519 | none | 22,451,519 | 0 |
| GE_DLX-8-MONO2-Multiframe | 56, 512, 512 | 4,204,655 | none | 4,204,655 | 0 |
| MR-MONO2-8-16x-heart | 16, 256, 256 | 379,515 | none | 379,515 | 0 |
| eCT_Supplemental | 2, 512, 512 | 114,638 | none | 114,638 | 0 |
| emri_small | 10, 64, 64 | 33,468 | none | 33,468 | 0 |
| NM-MONO2-16-13x-heart | 13, 64, 64 | 12,060 | none | 12,060 | 0 |
| the 14 sets | | 209,216,207 | | 195,887,327 | 13,328,880 |

The sieve never ends above kcr, as `sieve_le` proves. On each set the restore gives every sample back. The runs took from 0.07 s to 2 min 0 s, and at most 804,112 kB of memory, on organoid_l0c0.

The JWST ramp keeps its mean image as the 15 December entry found. The entry then saved 24,233,594 bytes against a crystal of 70,951,554. The crystal of kcr now takes 49,404,660 bytes there, and the sieve saves 12,620,332 of them. Its row bands save 5,284,270 bytes after the mean image, where the plane, row and column terms of 15 December cost bytes on HeLa. No run tests the order of the readers yet.

A strip can cost far more than it saves on the sets with a background of 0. On NM-MONO2-16-13x-heart the rest after the level of each frame takes 40,184 bytes against 12,060. On MR-MONO2-8-16x-heart it takes 863,027 against 379,515.

A term above 0 takes a sample of 0 below 0, and the lane wraps it to the top. The rest then jumps between 0 and 65,535. This cause is a hypothesis, and the next run tests it. A term that departs from its greatest value, and not its mean, adds to each sample and never takes one below 0.

| check | result |
|---|---|
| the readers' cases: a field that is the level plus one term of each shape, the rounding of a half and the refusals | 10 of 10 pass |
| the whole test of the catalog, with no C library | 38 of 38 pass, no warning |
| the same test under ASan and UBSan | 38 of 38 pass |
| arto, built by build_arto.sh on the Pi | no warning |
| the restore of the kept terms on the 14 sets | each gives every sample back |

## The sieve's offers left out the kept terms: a correction, and the wrap of the lane (R6)

The entry above is wrong. Its offers counted the term and the rest alone, and left out the crystals of the terms that the sieve kept before. A later offer thus weighed less than the set costs. On jwst_nircam the row bands offered 36,800,475 bytes after the mean image, and the mean image's 5,874,771 bytes were not in it. The sieve then kept strips that cost bytes. Its total of 13,328,880 bytes and its table are void.

An offer now holds the kept terms, the new term and its shift, and the rest. The report prints each part. Strip.lean asks for this count: each offer is the bytes of the set with one more term taken out.

The same run tested the wrap of the lane. Each reader now reads its rounded means with a level of 0, and kcr prices those. The term then adds the least sample less those means, an exact integer that `noise_term_lowest` gives. The rest's least sample is thus 0, and no sample wraps below 0. A scratch build kept the old form, each term less the field's rounded mean, with the counts fixed. Both builds ran on the same 14 stacks on the Raspberry Pi 5.

| set | kcr | the mean form | kept | the shifted form | kept |
|---|---|---|---|---|---|
| jwst_nircam | 49,404,660 | 42,084,745 | the mean image | 42,027,701 | the mean image |
| hst_acs | 57,355,532 | 57,033,292 | the level of each frame | 57,033,296 | the level of each frame |
| ct_torso | 13,926,579 | 13,763,251 | the mean image | 13,763,251 | the mean image |
| keck_lris | 22,451,519 | 22,451,519 | none | 22,336,066 | the row bands, the level of each frame |
| ccd_light | 25,870,651 | 25,768,930 | the row bands | 25,868,088 | the mean image |
| organoid_l0c0 | 31,412,628 | 31,412,628 | none | 31,378,542 | the level of each frame |
| OBXXXX1A_2frame | 102,890 | 88,180 | the row bands | 53,396 | the row bands |
| GE_DLX-8-MONO2-Multiframe | 4,204,655 | 4,204,655 | none | 4,174,999 | the mean image |
| sdss_cube | 3,875,935 | 3,856,248 | the level of each frame | 3,856,244 | the level of each frame |
| eCT_Supplemental | 114,638 | 114,638 | none | 114,078 | the mean image |
| US-MONO2-8-8x-execho | 71,477 | 71,405 | the level of each frame | 71,405 | the level of each frame |
| MR-MONO2-8-16x-heart | 379,515 | 379,515 | none | 379,515 | none |
| emri_small | 33,468 | 33,468 | none | 33,468 | none |
| NM-MONO2-16-13x-heart | 12,060 | 12,060 | none | 12,060 | none |
| the 14 sets | 209,216,207 | 201,274,534 | | 201,102,109 | |

The mean form ends 7,941,673 bytes under kcr, and the shifted form 8,114,098. Every restore of the 28 runs gives every sample back. The wrap was the cause on the sets with a background of 0. On NM-MONO2-16-13x-heart the rest after the level of each frame took 40,184 bytes in the first run, and takes 12,200 with the shift. On MR-MONO2-8-16x-heart it took 863,027 and takes 381,551. Neither set keeps a term now, and each stays at kcr's count.

The shift wins on seven sets, ties on five and loses on two. It loses 4 bytes on hst_acs, and 99,158 on ccd_light. There the shift lets the mean image of 2 frames in first, and it saves 2,563 bytes. After it the row bands cost bytes. In the mean form the mean image did not pass, and the row bands saved 101,721 bytes.

The sieve takes its readers in one order, and the first kept term can bar a better one. The order is the next experiment. The shifted form stays in arto.

The JWST ramp keeps its mean image alone. The sieve ends 7,376,959 bytes under kcr's 49,404,660 there. Its row bands, column bands and level of each frame each cost bytes after the mean image.

| check | result |
|---|---|
| the test of the catalog, with the cases of `noise_term_lowest` | 41 of 41 pass, and the same under ASan and UBSan |
| arto with the counts fixed, and the scratch build of the mean form | both build with no warning |
| the restores of the 28 runs | each gives every sample back |

## The period moves down to includes/compute/period, with a host body (R6)

The reader of periodic interference needs the period of each axis, and arto cannot reach into the engine. The user chose to move the period down to includes/compute/period. The period counts the pairs of equal samples at each lag of each axis. A null shuffles each line along one axis, 19 times. The period is the smallest lag whose peak clears the band of the null.

The shared C, period.c, holds the lattice, the selection, the null, the read, the draw and the printed lines. Two bodies hold the counts and the shuffle. A program links one of them: period_device.cu with a device, and period_host.c with none. The key of each shuffle is one function, which the kernel and the loop of the host both call. The device body takes its cells from the platform calls, and links no part of tessera. The record of the engine stays in src/, in period_record.h and period_record.cu.

| check | result |
|---|---|
| the device test of the period, against its host reference | 707 of 707 pass |
| the test of the record | 47 of 47 pass |
| the host test: three volumes of the device test, the direct count of each lag, the planted periods and a refusal | 12 of 12 pass |
| the 10 measurement lines of the host test against the device test's | the 10 are equal |
| the engine build, with the period from includes/ | builds |

## The device's floors copied past the host's cell on a strip that overflows (device)

Device arto stopped with an access violation on adv_noise16 and adv_tile. On those two sets a strip of the floors overflows its room, and the host then codes that floor again. The range counts each byte past the room, and so its length passes the room. The copy out of the device took each floor up to the length of its last strip. Thus it wrote past the host's cell, over the head of the next cell of the pool.

The copy now stops at the end of the room where the last strip overflows. Device arto then writes the same crystals as host arto on both sets.

| set | host arto | device arto |
|---|---|---|
| adv_noise16 | 8,581,996 bytes, root 18e0d5b5 | 8,581,996 bytes, the same file |
| adv_tile | 8,453,276 bytes, root 7a0bc75b | 8,453,276 bytes, the same file |

The six files of the check give their six roots on both programs. Device arto codes them in 2.29 s, 2.04 s, 6.68 s, 15.72 s, 16.04 s and 16.43 s on the RTX 3070.

On these two sets each crystal is larger than its source, by 193,388 and 64,668 bytes. That is open.

## The reader of periodic interference over 31 sets (R6)

The reader of catalog row 36 is includes/compute/instrument/noise_catalog/noise_periodic.c. It reads the period of the rows and the period of the columns. For each axis with a period p, the term is the profile of one period. At each phase the profile holds the rounded mean of every sample at that phase, over every frame.

The term is a depth along its axis. It takes the shift of `noise_term_lowest`, as each term of arto -N does. A refusal leaves the field whole.

The coder kcr prices each part, head and all. The offer is the profile as a crystal, the two bytes of p, the two bytes of the shift, and the rest as a crystal. Each offer stands alone, with no term before it. The null takes 19 draws, the Monte Carlo test at 5 percent of Hope (1968). The reader has no other constant.

The sets are the 14 stacks of frames_apart and the 17 of more_stacks, copied from the Raspberry Pi 5. The bench deps/arto/utils/bench/noise_periodic links the parts of device arto, and it ran on the RTX 3070. A budget of 6 GiB holds each whole field.

| set | axis | p | term | rest | offer | kcr | offer less kcr |
|---|---|---|---|---|---|---|---|
| keck_lris | rows | 11 | 166 | 22,249,671 | 22,249,841 | 22,451,519 | −201,678 |
| jwst_nircam | columns | 2 | 158 | 49,404,092 | 49,404,254 | 49,404,660 | −406 |
| US-MONO2-8-8x-execho | rows | 2 | 154 | 71,477 | 71,635 | 71,477 | +158 |
| US-MONO2-8-8x-execho | columns | 11 | 158 | 71,901 | 72,063 | 71,477 | +586 |
| adv_checker | rows | 2 | 158 | 1,836,635 | 1,836,797 | 1,836,635 | +162 |
| adv_checker | columns | 2 | 158 | 1,836,635 | 1,836,797 | 1,836,635 | +162 |
| adv_tile | rows | 64 | 287 | 8,458,863 | 8,459,154 | 8,453,267 | +5,887 |
| adv_tile | columns | 64 | 287 | 8,464,467 | 8,464,758 | 8,453,267 | +11,491 |
| ccd_bias | rows | 3 | 154 | 110,031,704 | 110,031,862 | 110,031,704 | +158 |
| ccd_bias | columns | 8 | 154 | 110,031,704 | 110,031,862 | 110,031,704 | +158 |
| ccd_dark | rows | 3 | 154 | 112,006,096 | 112,006,254 | 112,006,096 | +158 |
| ccd_dark | columns | 8 | 158 | 112,013,524 | 112,013,686 | 112,006,096 | +7,590 |
| ccd_light | rows | 740 | 312 | 25,873,195 | 25,873,511 | 25,870,651 | +2,860 |
| ccd_light | columns | 40 | 154 | 25,870,647 | 25,870,805 | 25,870,651 | +154 |
| hst_acs | rows | 2 | 154 | 57,381,460 | 57,381,618 | 57,355,532 | +26,086 |

The other 22 sets have no period on either axis. They are ccd_flat, adv_stripes, adv_constant, adv_impulse, adv_labels, adv_mask, adv_noise12, adv_noise16, adv_palette, adv_ramp, adv_shifted, adv_swapped, ct_torso, hela01, organoid_l0c0, sdss_cube, GE_DLX-8-MONO2-Multiframe, MR-MONO2-8-16x-heart, NM-MONO2-16-13x-heart, OBXXXX1A_2frame, eCT_Supplemental and emri_small. On each of the 31 sets the restore gives every sample back.

Two offers pay. On keck_lris the period of 11 rows saves 201,678 bytes against kcr. The four readers of arto -N end at 22,336,066 on that set, and the offer alone ends 86,225 bytes under them. On jwst_nircam the period of 2 columns saves 406 bytes alone. The sieve keeps the mean image there first, and no offer after it ran.

The adversarial sets show the bound of the term. adv_tile repeats one tile of 64 by 64, and the reader finds 64 on each axis. Its profile is the mean of the tile along one axis, and the mean of random values is nearly flat. Thus the strip takes almost nothing, and the offer costs bytes. adv_checker is the same case with a period of 2. A term of one axis cannot hold a pattern of two axes. adv_stripes holds a random value in each row, constant along it. No lag along the rows repeats, and a constant line gives the null the same counts as the line. Thus neither axis has a period, and the row bands of arto -N are its term.

On the stacks of the CCD, ccd_bias and ccd_dark have periods of 3 rows and 8 columns. Their profiles strip to a rest of the same bytes, or more. The bias of those sets has a period but no amplitude that kcr does not already take. ccd_flat has no period.

The host body reads the same periods as the device body on the five sets it ran: US-MONO2-8-8x-execho, adv_checker, adv_tile, sdss_cube and keck_lris. The host body is slow. On the 5960X it reads keck_lris in 567.8 s, adv_checker in 115.9 s and sdss_cube in 76.3 s. The device reads them in 3.7 s, 0.9 s and 0.6 s. The device reads ccd_bias, 168,304,640 samples, in 77.4 s.

The comparison with the ends of the E2 sieve waits for its full table.

| check | result |
|---|---|
| the test of the reader: a planted period of 12 columns, its profile, the strip, the restore and three refusals | 8 of 8 pass |
| the test of the catalog | 38 rows of the Lean, 38 of the C, 0 differ |
| host arto and device arto, each with the period linked | both build, and the six roots hold on both |
| the restores of the 31 sets | each gives every sample back |

## The sieve in two passes, with the step, the ranks, the clips and the impulses (R6)

The entry before ended on the order of the readers. On ccd_light the mean image came in first, and it barred the row bands, which saved more. This entry tests a sieve with no fixed order. It also adds four readers from the catalog, and Scales.lean proves the step and the ranks.

The four new readers:

- the common step, for 14 gain: the least sample, and the greatest common divisor of each sample less it;
- the ranks of the values, for 25 a transfer curve that bends: the table of the values present, and each sample as its place in it;
- the clipped samples, for 22: each sample at 0 or at the top of the lane, as a point;
- the impulses, for 31 impulses and 10 clock-induced charge: each sample past a fence, as a point.

A point's departure is its distance from the nearer neighbor in its row. The fence of the impulses is Tukey's far-out fence over those departures, Q3 + 3(Q3 - Q1). Its quartiles are exact, at the ranks ceil(n/4) and ceil(3n/4). A point costs its address after the last point's, in three words, and its value. A term takes at most one point for each 16 samples, since a point takes four words where a sample takes one.

The first pass offers each reader alone against the source. The second offers the readers that paid alone, the least sum first. Each offer holds the kept terms, the new term and the rest, as Strip.lean asks. The fixed order below is the shifted form of the entry before on the first 14 sets. On the 17 more sets it is a new run of that build. Both ran on the Raspberry Pi 5.

| set | kcr | the fixed order | the two passes | kept, in order |
|---|---|---|---|---|
| GE_DLX-8-MONO2-Multiframe | 4,204,655 | 4,174,999 | 4,174,999 | the mean image |
| MR-MONO2-8-16x-heart | 379,515 | 379,515 | 200,238 | the common step |
| NM-MONO2-16-13x-heart | 12,060 | 12,060 | 12,060 | none |
| OBXXXX1A_2frame | 102,890 | 53,396 | 53,396 | the row bands |
| US-MONO2-8-8x-execho | 71,477 | 71,405 | 71,405 | the level of each frame |
| ccd_light | 25,870,651 | 25,868,088 | 25,739,924 | the level of each frame, the ranks of the values, the mean image |
| ct_torso | 13,926,579 | 13,763,251 | 13,756,831 | the ranks of the values, the mean image |
| eCT_Supplemental | 114,638 | 114,078 | 86,294 | the ranks of the values, the mean image |
| emri_small | 33,468 | 33,468 | 33,468 | none |
| hst_acs | 57,355,532 | 57,033,296 | 56,700,954 | the ranks of the values, the level of each frame |
| jwst_nircam | 49,404,660 | 42,027,701 | 42,027,701 | the mean image |
| keck_lris | 22,451,519 | 22,336,066 | 22,231,593 | the ranks of the values |
| organoid_l0c0 | 31,412,628 | 31,378,542 | failed | |
| sdss_cube | 3,875,935 | 3,856,244 | 3,856,124 | the level of each frame, the ranks of the values |
| adv_checker | 1,836,635 | 1,836,635 | 865 | the common step |
| adv_constant | 245 | 245 | 241 | the common step |
| adv_impulse | 1,880,875 | 1,880,875 | 1,107,497 | the clipped samples |
| adv_labels | 1,015,687 | 1,015,687 | 528,123 | the ranks of the values |
| adv_mask | 20,998 | 20,998 | 20,998 | none |
| adv_noise12 | 6,479,659 | 6,479,659 | 6,479,659 | none |
| adv_noise16 | 8,581,987 | 8,581,987 | 8,581,987 | none |
| adv_palette | 8,147,499 | 8,147,499 | 5,063,195 | the ranks of the values |
| adv_ramp | 8,686 | 8,686 | 981 | the ranks of the values |
| adv_shifted | 2,044,911 | 2,044,911 | 560,907 | the common step |
| adv_stripes | 2,207,755 | 4,656 | 4,656 | the row bands |
| adv_swapped | 7,621,399 | 7,621,399 | 7,450,509 | the ranks of the values |
| adv_tile | 8,453,267 | 8,453,267 | 6,167,620 | the ranks of the values |
| ccd_bias | 110,031,704 | 110,031,704 | 110,013,520 | the ranks of the values |
| ccd_dark | 112,006,096 | 111,978,724 | 111,969,648 | the level of each frame, the ranks of the values |
| ccd_flat | 204,539,368 | 204,289,663 | 204,112,638 | the level of each frame, the ranks of the values |
| hela01 | 44,967,788 | 44,967,541 | failed | |
| the 29 sets that both ran | 652,680,350 | 642,120,162 | 631,008,031 | |

On the 29 sets that both runs finished, the two passes end 11,112,131 bytes under the fixed order. No set ends higher, and every restore gives every sample back. The fixed order ends 10,594,521 bytes under kcr on all 31 sets.

The step takes adv_checker from 1,836,635 bytes to 865, adv_shifted from 2,044,911 to 560,907, and MR-MONO2-8-16x-heart from 379,515 to 200,238. The ranks are in the end of 14 sets. They save 3,084,304 bytes on adv_palette, 2,285,647 on adv_tile and 487,564 on adv_labels. On ccd_light the level of each frame now comes in first, and the sieve ends at 25,739,924 bytes, under both forms of the entry before. The clipped samples save 773,378 bytes on adv_impulse, the one set where a point term is in the end.

The impulses pay alone on adv_impulse only, and the clipped samples pay more there. On OBXXXX1A_2frame most departures are 0, and thus Q1, Q3 and the fence are 0. Each sample that departs at all becomes a point, and the term costs 70,230 bytes. A .stack file gives no width of its samples, and so the top of a clip is 65,535 on each 16-bit stack. On adv_noise12, a set of 12 bits, the clip reader never looks for 4,095.

Two runs failed. On hela01 the system's out-of-memory killer took arto at 5,214,912 kB, since a second run of arto shared the Pi's 8,251,584 kB. On organoid_l0c0 the pool of the program refused a cell of 1,142,387,510 bytes on the temporary tier. A scratch build with debug lines resolved the call chain: compression_context_encode under entry_iapx_encode, from the price of the clipped samples.

The sieve laid the 4,383,127 points of organoid_l0c0 out as four rows. The coder kcr cuts each row into strips of 64 columns, each with its own model and 4,096 bytes of room. Four rows of 4,383,127 points thus took 8,538,172,960 bytes before that cell.

The sieve now lays the points out as four squares, each of side ceil(sqrt(n)), and the rows past the last point hold 0. A scratch build printed the bytes in use around each price on adv_impulse. Each price gave back every byte it took, and so the pool lost no cell. A build with the squares ran the 10 adversarial sets with a point term, OBXXXX1A_2frame and organoid_l0c0.

| set | reader | four rows | four squares |
|---|---|---|---|
| adv_impulse | the clipped samples | -773,378 | -772,706 |
| adv_impulse | the impulses | -762,182 | -761,586 |
| adv_mask | the impulses | +46,102 | +58,394 |
| OBXXXX1A_2frame | the impulses | +70,230 | +80,902 |
| adv_palette | the impulses | +1,296 | +1,607 |
| adv_labels | the impulses | +340 | +427 |
| adv_noise12 | the clipped samples | +3,537 | +3,720 |
| adv_noise16 | the clipped samples | +443 | +495 |
| adv_ramp | the impulses | +843 | +891 |
| adv_ramp | the clipped samples | +259 | +259 |
| adv_swapped | the clipped samples | +179 | +179 |
| organoid_l0c0 | the clipped samples | failed | +1,541,331 |
| organoid_l0c0 | the impulses | failed | +705,007 |

A sign is the offer's change against the source alone. The squares never cost less than the rows. The points follow one axis, and the square sets each point under one a whole side before it. The squares stay, since the rows fail at scale. Whether kcr bounds its strips on one long row is a question for the user. On organoid_l0c0 the sieve now ends at 31,344,104 bytes with the ranks of the values, 68,524 under kcr and 34,438 under the fixed order.

| check | result |
|---|---|
| the test of the catalog, with the step, the ranks, the clips and the impulses | 54 of 54 pass, and the same under ASan and UBSan |
| the catalog's rows against the Lean | 38 of 38 equal |
| arto with the squares, built by build_arto.sh on the Pi | no warning |
| the restores of the 29 runs of the two passes and the 12 runs of the squares | each gives every sample back |

## The rest priced with the frames apart (R6)

The frames-apart build of 17 December codes each frame of a stack as a tower of its own. Its switch, ENTRY_FRAMES_APART, is not on main. A scratch build of the two-pass sieve priced the source and each rest both ways, and took the smaller. Its points lie in one row, as in the run before the squares. It ran the 31 sets on the Raspberry Pi 5, beside the two-pass run.

The table holds the sets where the two runs differ. On the other 23 of the 28 sets that both finished, the starts and the ends are equal.

| set | kcr | kcr, the smaller form | the two passes | the two passes, the smaller form | kept, the smaller form |
|---|---|---|---|---|---|
| OBXXXX1A_2frame | 102,890 | 67,434 | 53,396 | 53,396 | the row bands |
| ccd_light | 25,870,651 | 25,566,959 | 25,739,924 | 25,560,379 | the ranks of the values |
| eCT_Supplemental | 114,638 | 96,514 | 86,294 | 75,198 | the ranks of the values |
| sdss_cube | 3,875,935 | 3,801,755 | 3,856,124 | 3,801,383 | the ranks of the values |
| ccd_bias | 110,031,704 | 110,002,456 | 110,013,520 | 109,940,268 | the ranks of the values |
| the 28 sets | 595,324,818 | 594,864,118 | 574,307,077 | 573,988,443 | |

On the 28 sets the smaller form ends 318,634 bytes under the two passes. Every restore of the 29 runs that finished gives every sample back. The gains of the sieve and of the frames apart do not add. On OBXXXX1A_2frame the frames apart take kcr from 102,890 bytes to 67,434, and both sieves end at 53,396.

With the frames apart, the sieve keeps the ranks alone on ccd_light, eCT_Supplemental and sdss_cube. In the whole form it also kept the level of each frame, the mean image, or both. A hypothesis: the tower of each frame holds the frame's level at its root, and a term for the level then has nothing to take. No run tests it yet.

The run on hst_acs failed, since the out-of-memory killer took arto at 4,988,752 kB with the two-pass run beside it. The run on organoid_l0c0 failed in the one row of its points, as in the two-pass run. The run on hela01 finished, at 44,967,541 bytes with the level of each frame, 247 under kcr.

## The two-pass sieve over the 31 sets on the device host (R6)

The Pi's 8,251,584 kB could not hold two runs of arto at once, and the runs of hela01 and hst_acs failed there. The device session ran the committed sieve, main at 22e18b0fc, on a 5960X with 64 GB. It ran host arto under Windows over the 31 sets, one at a time. Every exit is 0, and every restore gives every sample back.

The Pi also ran this build on 12 sets: the 10 adversarial sets with a point term, OBXXXX1A_2frame and organoid_l0c0. Each of the 12 ends at the same byte count on both machines, with the same terms kept. The coder and the sieve thus give one count on an Arm host under Linux and on an x86 host under Windows.

| set | kcr | the fixed order | the two passes, the points in squares | kept, in order |
|---|---|---|---|---|
| GE_DLX-8-MONO2-Multiframe | 4,204,655 | 4,174,999 | 4,174,999 | the mean image |
| MR-MONO2-8-16x-heart | 379,515 | 379,515 | 200,238 | the common step |
| NM-MONO2-16-13x-heart | 12,060 | 12,060 | 12,060 | none |
| OBXXXX1A_2frame | 102,890 | 53,396 | 53,396 | the row bands |
| US-MONO2-8-8x-execho | 71,477 | 71,405 | 71,405 | the level of each frame |
| ccd_light | 25,870,651 | 25,868,088 | 25,739,924 | the level of each frame, the ranks of the values, the mean image |
| ct_torso | 13,926,579 | 13,763,251 | 13,756,831 | the ranks of the values, the mean image |
| eCT_Supplemental | 114,638 | 114,078 | 86,294 | the ranks of the values, the mean image |
| emri_small | 33,468 | 33,468 | 33,468 | none |
| hst_acs | 57,355,532 | 57,033,296 | 56,700,954 | the ranks of the values, the level of each frame |
| jwst_nircam | 49,404,660 | 42,027,701 | 42,027,701 | the mean image |
| keck_lris | 22,451,519 | 22,336,066 | 22,231,593 | the ranks of the values |
| organoid_l0c0 | 31,412,628 | 31,378,542 | 31,344,104 | the ranks of the values |
| sdss_cube | 3,875,935 | 3,856,244 | 3,856,124 | the level of each frame, the ranks of the values |
| adv_checker | 1,836,635 | 1,836,635 | 865 | the common step |
| adv_constant | 245 | 245 | 241 | the common step |
| adv_impulse | 1,880,875 | 1,880,875 | 1,108,169 | the clipped samples |
| adv_labels | 1,015,687 | 1,015,687 | 528,123 | the ranks of the values |
| adv_mask | 20,998 | 20,998 | 20,998 | none |
| adv_noise12 | 6,479,659 | 6,479,659 | 6,479,659 | none |
| adv_noise16 | 8,581,987 | 8,581,987 | 8,581,987 | none |
| adv_palette | 8,147,499 | 8,147,499 | 5,063,195 | the ranks of the values |
| adv_ramp | 8,686 | 8,686 | 981 | the ranks of the values |
| adv_shifted | 2,044,911 | 2,044,911 | 560,907 | the common step |
| adv_stripes | 2,207,755 | 4,656 | 4,656 | the row bands |
| adv_swapped | 7,621,399 | 7,621,399 | 7,450,509 | the ranks of the values |
| adv_tile | 8,453,267 | 8,453,267 | 6,167,620 | the ranks of the values |
| ccd_bias | 110,031,704 | 110,031,704 | 110,013,520 | the ranks of the values |
| ccd_dark | 112,006,096 | 111,978,724 | 111,969,648 | the level of each frame, the ranks of the values |
| ccd_flat | 204,539,368 | 204,289,663 | 204,112,638 | the level of each frame, the ranks of the values |
| hela01 | 44,967,788 | 44,967,541 | 44,967,541 | the level of each frame |
| the 31 sets | 729,060,766 | 718,466,245 | 707,320,348 | |

On the 31 sets the sieve ends at 707,320,348 bytes against kcr's 729,060,766, and 21,740,418 under it. It ends 11,145,897 bytes under the fixed order. On the 29 sets of the Pi's run of the two passes, it ends 672 bytes higher. Those 672 bytes are the cost of the squares on adv_impulse.

The largest peak of the working set is 1,929,932 kB, on ccd_flat, in 515.8 s. Each run takes less than a quarter of the Pi's memory. The two failures on the Pi thus came from two runs at once.

## Where the crystal grows past its source, and three other forms of the same samples (host)

The crystals of adv_noise16 and adv_tile pass their samples, by 193,379 and 64,659 bytes. The bench deps/arto/utils/bench/kcr_growth codes each of the 31 stacks in three forms, with the parts of host arto on the 5960X:

- the crystal: the 5/3 tower lifts the samples, and kcr codes the coefficients;
- the flat form: kcr codes the samples with no floor lifted;
- the byte form: the byte coder of kcr codes the samples' bytes, with the matches of deflate.

The bench also reads the range of the coefficients of the lift.

| set | the samples' bytes | the crystal's stream | the flat form | the byte form |
|---|---|---|---|---|
| adv_noise16 | 8,388,608 | 8,581,832 | 8,409,368 | 8,489,544 |
| adv_noise12 | 8,388,608 | 6,479,503 | 6,306,580 | 6,747,170 |
| adv_tile | 8,388,608 | 8,453,109 | 8,398,211 | 204,236 |

The crystal's head takes 155 to 158 bytes of each crystal.

There are two causes. The first is the lift. On samples with no correlation the lift has nothing to remove, and each prediction adds the noise of its neighbors. The coefficients of adv_noise16 span -109,198 to 108,222, where its samples span 0 to 65,535.

The lift costs 172,464 bytes on adv_noise16 and 172,923 on adv_noise12. That is about 0.33 bits a sample on each, at 16 bits and at 12. The second cause is the coder. With no lift, kcr still passes the samples of adv_noise16 by 20,760 bytes, about 0.04 bits a sample.

adv_tile repeats one tile of 64 by 64 random samples. Kcr sees each sample alone, and so it codes the tile like noise. The byte form finds the repeats, and it takes 204,236 bytes against the crystal's 8,453,267.

The four forms are the crystal, the flat form, the byte form and the raw samples. A crystal that takes the least of them changes 11 of the 31 sets. Each other form below pays the same head as the crystal.

| set | the least form | the crystal | the least | saves |
|---|---|---|---|---|
| adv_tile | the byte form | 8,453,267 | 204,394 | 8,248,873 |
| adv_palette | the byte form | 8,147,499 | 1,357,586 | 6,789,913 |
| adv_stripes | the byte form | 2,207,755 | 31,955 | 2,175,800 |
| adv_checker | the byte form | 1,836,635 | 30,351 | 1,806,284 |
| adv_labels | the byte form | 1,015,687 | 119,140 | 896,547 |
| hst_acs | the byte form | 57,355,532 | 56,470,884 | 884,648 |
| adv_noise16 | the raw samples | 8,581,987 | 8,388,763 | 193,224 |
| adv_noise12 | the flat form | 6,479,659 | 6,306,736 | 172,923 |
| OBXXXX1A_2frame | the byte form | 102,890 | 56,182 | 46,708 |
| MR-MONO2-8-16x-heart | the flat form | 380,859 | 368,312 | 12,547 |
| adv_mask | the flat form | 20,998 | 14,225 | 6,773 |
| the 31 sets | | 730,378,573 | 709,144,333 | 21,234,240 |

The byte form beats the crystal on two sets of real data: hst_acs by 884,648 bytes and OBXXXX1A_2frame by 46,708. A coder of runs of bytes thus finds a structure in them that kcr does not model. On the other 20 sets the crystal stays the least. On jwst_nircam the byte form takes 84,344,075 bytes, and the crystal 49,404,660.

The raw form bounds a crystal at its samples and its head. The head stays: a crystal of adv_noise16 in the raw form passes its samples by 155 bytes.

| check | result |
|---|---|
| the bench over the 31 stacks, three codes of each | 31 of 31 run |
| the crystal of each set against the kcr count of the reader bench | equal on 24 sets |

The crystal here takes the extent of the source, as arto writes it. The sieve and the reader bench fold the frames onto one axis. Thus seven sets of more than one axis of frames differ, organoid_l0c0 the most: 32,681,935 here against 31,412,628 there.

## The sieve over 40 camera raws (R6)

Until now the corpus had one bit depth and one color form, from one group of sensors. The 45 DNG files of the corpus's independent/dng add the color CMOS sensors of phones, drones, scanners and cinema cameras. LibRaw 0.21.4 wrote the raw mosaic of each as one frame of a .stack. Five files gave no mosaic, and the table below leaves them out:

| file | LibRaw's answer |
|---|---|
| Canon EOS-1D X, 1:1 | Only Bayer-pattern RAW files supported |
| Light L16, 4:3 | Only Bayer-pattern RAW files supported |
| Adobe DNG Converter, Canon EOS 5D Mark III, rgb | Only Bayer-pattern RAW files supported |
| moto g8plus | Unsupported file format or not RAW file |
| Samsung SM-G973U | Unsupported file format or not RAW file |

The 40 mosaics reach their greatest samples at 341, 981, 1,023, 4,095, 16,383, 32,760, 39,395, 50,076, 63,192, 65,272 and 65,520. arto -N with the two-pass sieve ran over each on the Pi, one run at a time. A build at ccf0bbbf4 replaced the binary partway, and that commit moved one header that arto does not read. Every exit is 0, and 40 of 40 restores give every sample back.

| | bytes |
|---|---|
| kcr alone, the 40 mosaics | 458,060,420 |
| the end of the two-pass sieve | 391,122,952 |
| the gain | 66,937,468 |

The common step leads on 10 sets, the Parrot Anafi the most: 22,302,667 to 11,603,483. The ranks lead on 11 sets. The Leica M8 file holds 8-bit values, and its ranks and row bands take it from 11,912,483 to 5,128,609. The two Blackmagic cinema cameras lose 1,519,432 and 7,346,968 bytes to their ranks. Eleven sets keep no term, among them the Fujifilm X100S, the HTC 10, the Raspberry Pi HQ camera and the Sigma fp.

The impulse reader pays alone on one set, the Pentax K10D, by 416 bytes. It costs up to 2,778,203 bytes on the Kandao QooCam 8K, and offers no term on 12. A Bayer mosaic puts a red, green or blue sample at each place. A guess, untested: a sample among neighbors of another color looks like an impulse to the fence.

## TESS: samples of 32 bits on a table of 16 (R6)

The lane of kcr holds 16 bits, and the ingest lays each wider sample out as words, each word a tower of its own. The raw full frames of TESS (`_ffir.fits` on MAST) hold sums of 900 reads of 2 seconds, as int32. Every one of the 4,438,608 samples of a frame passes 65,535. Four frames in a row from one CCD form a cube of 4 by 2,078 by 2,136, 71,017,728 bytes as int32. A scratch coder, `wide_limbs.c`, takes an int32 cube through kcr's own tower and coder, with no cap at 16 bits. It decodes each layout and compares every sample.

Sector 1, camera 1, CCD 1, every decode exact:

| layout | bytes |
|---|---|
| each sample whole, less the cube's least, one tower | 24,147,282 |
| each sample whole as it is, one tower | 24,147,284 |
| the low word and the high word as two towers, as the ingest lays them | 24,355,432 |
| arto, the samples less the least | 24,425,443 |
| arto, the samples as they are | 25,446,189 |
| the low and high words as frames of one tower | 33,804,719 |
| the low and high words side by side along x | 46,263,497 |
| zstd -19 --long=27, the int32 cube | 21,166,963 |
| xz -9e, the int32 cube | 18,667,108 |
| fpack, Rice | 32,088,960 |

The whole sample in one tower beats the two words by 208,150 bytes, and needs no shift. Two words of one sample are no neighbors, and a lift across them costs bytes. As arto writes them, the words of the samples as they are cost 1,020,746 bytes more than the words of the shifted samples. Yet xz codes the cube in 18,667,108 bytes, 5,480,174 under kcr's best. The data thus carry a structure that kcr's lift does not see.

The cube holds 15,724 distinct values, from 3,308,291 to 36,048,794. The steps between them run from 32 to 230,520, and grow with the flux. TESS requantizes each sum on board through a table before downlink. MAST publishes that table as `tess2018154223256-00002_405-0720-crm-ffi-requant-table.xml`, with 65,536 entries and a fixed offset of 3,355,400. Each of the 15,724 values is an entry of that table, with 0 misses. A sample of 32 bits in the archive thus carries an index of 16 bits.

As the rank of each sample among the cube's distinct values, the cube codes in kcr's tower like this:

| group | frames | reads | distinct | samples whole | ranks | table of steps | ranks and table | zstd | xz |
|---|---|---|---|---|---|---|---|---|---|
| sector 1, camera 1, CCD 1 | 4 | 900 | 15,724 | 24,147,282 | 10,192,317 | 15,099 | 10,207,416 | 21,166,963 | 18,667,108 |
| sector 1, camera 3, CCD 2 | 4 | 900 | 16,210 | 23,858,409 | 10,302,383 | 15,304 | 10,317,687 | 22,097,086 | 19,397,264 |
| sector 40, camera 2, CCD 4 | 4 | 300 | 13,267 | 24,136,710 | 10,838,018 | 10,506 | 10,848,524 | 24,062,268 | 20,929,976 |

The ranks and their table end 8,459,692, 9,079,577 and 10,081,452 bytes under xz. The table of steps lies in a square of int32, the first value and then each step, and kcr codes it in the same tower. Each rank and each table decodes to every value, and the table at each rank gives back every sample.

On the first group the index in the published table codes in 10,197,655 bytes, 5,338 more than the ranks. Its table would cost bytes too, and the ranks need no table from outside the crystal.

Camera 3, CCD 2 sits on the same published table: 16,210 of 16,210 values. Sector 40 does not. Its frames sum 300 reads over 10 minutes, and 48 of its 13,267 values fall on the FFI table, 11 on the other published table. A copy of the FFI table divided by 3 meets at most 155 of them. The table of sector 40 is thus no scale of the published one, and MAST's models folder holds no other. The census of the cube finds it all the same.

`noise_ranks_read` takes values of 16 bits, and arto -N refuses any element wider than 16. The sieve thus cannot reach this structure today. The rank has to come before the split into words, or the census has to take wider values. Both change the ingest, and the user decides them.

| check | result |
|---|---|
| the three layouts of each group through `wide_limbs`, each decoded | 9 of 9 exact |
| the ranks and the table of steps of each group, each decoded | 6 of 6 exact |
| the published table at each value of the first two groups | 31,934 of 31,934 values |
| arto over the four FITS layouts of the first group, each written back | 4 of 4 exact |
| the 12 frames and the two tables on the share | SHA256SUMS written |

The frames, the tables, `wide_limbs.c` and the scripts sit on the share under corpus/sensors. The device session has the same message, with a full sector of one CCD to run on its 64 GB.

## Five other sensors, the general coders beside the sieve, and where they win (R6)

The share now holds five more sensor sets under corpus/sensors, each with its source and license in fetch_sensors.sh:

| folder | sensor | source |
|---|---|---|
| thermal_ici | a 640x480 microbolometer, 5,186 frames of .x16 | Zenodo 4958643, CC BY 4.0 |
| xray_walnut | a Hamamatsu C7942CA-22 flat panel, 100 projections | Zenodo 6986012, CC BY 4.0 |
| depth_tum | the depth of a Kinect, 798 PNGs of 16 bits | TUM RGB-D fr1/xyz, CC BY 4.0 |
| em_counting | a K3 in counting mode, one movie of 76 frames | EMPIAR-11904, CC0 |
| sar_umbra | Umbra SAR, one GEC image of 16001x16001 | Umbra open data, CC BY 4.0 |

The EM movie broke off twice on the server's side, and curl resumed it to its full 333,631,030 bytes. All 76 of its frames read whole. A piece of each set fits the Pi: 64 thermal frames, 8 projections, the first 64 depth frames, 4 EM frames and the 4,096 by 4,096 middle of the SAR image. The scripts sit in corpus/sensors/tools on the share.

| piece | samples | distinct | kcr | the sieve | kept | xz | zstd | kcr, no floor lifted |
|---|---|---|---|---|---|---|---|---|
| thermal | 19,660,800 | 3,345 | 12,712,271 | 12,638,197 | row and column bands | 18,210,932 | 21,107,071 | 20,446,531 |
| X-ray | 42,434,560 | 1,978 | 29,926,643 | 29,895,062 | row bands | 36,498,100 | 41,220,768 | 41,277,926 |
| depth | 19,660,800 | 528 | 13,105,783 | 6,053,279 | ranks | 3,700,452 | 4,146,825 | 18,561,132 |
| EM, 8 bits | 94,279,680 | 229 | 22,835,783 | 22,834,477 | row bands | 15,885,512 | 15,914,775 | 14,372,125 |
| SAR, 8 bits | 16,777,216 | 255 | 12,470,159 | 12,470,159 | none | 9,620,600 | 10,177,149 | 9,006,237 |

Each of the five restores gives every sample back. The last column comes from the scratch coder `wide_limbs`, which skips the lift and codes one root band. On these pieces its lifted counts sit 155 to 157 bytes under arto's, the bytes of arto's head.

The lift pays on the thermal frames and the X-ray projections, and the sieve ends 5,572,735 and 6,603,038 bytes under xz there. It costs on the SAR image and the EM movie. A likely reading, untested: a neighbor predicts little of a speckle sample or of a sparse count. The lift then spreads each sample into its neighbors' differences. With no floor lifted, kcr ends 614,363 bytes under xz on the SAR piece and 1,513,387 under it on the EM piece. The device session builds a code that tries the lifted form and the flat form and keeps the smaller.

The EM run needed `-a tyx`, since the TIFF reader gives a stack of pages an axis outside t z y x. Its clip reader counts 61,890,671 points in a room of 5,892,481: the zeros of the counts at the floor, plus 198 hot samples at 255.

Two tries at a map refute on one set and fall short on the other:

| piece | the map | the rest | map and rest | the base |
|---|---|---|---|---|
| SAR, a map of the 7,310,343 samples at 1 | 2,281,185 | 12,269,355 | 14,550,540 | 12,470,003 |
| depth, a map of the 4,890,643 holes at 0, the rest as ranks | 261,803 | 4,453,722 | 4,715,525 | 13,105,628 |

The rest fills each marked sample with the unmarked sample before it in the scan, and the restore writes the mark back over it. On the SAR piece the speckle costs the bytes, and a map adds bytes to that. On the depth piece the map and the ranks end 1,337,754 bytes under the sieve. Yet xz still ends 1,015,073 under them. The depth samples repeat their left neighbor at 15,052,862 of 19,630,080 places, and xz codes such runs. The byte coder of the device session's change may meet them, and the depth piece goes to it.

## The 40 camera raws against the general coders (R6)

xz and zstd on the samples of each of the 40 mosaics, the 20 bytes of each stack's head left out:

| | bytes |
|---|---|
| kcr | 458,060,420 |
| the sieve | 391,122,952 |
| xz -9e | 465,158,744 |
| zstd -19 --long=27 | 542,308,930 |

xz ends under the sieve on two sets. The HUAWEI VOG-L29 holds 3 of its 4 places of the mosaic at multiples of 4. The fourth place holds 92,749 samples off that step, and the common step of the whole image thus comes out at 1. Its quotient by 4 and its remainder, each coded by kcr, take 4,963,173 and 181,795 bytes. Their 5,144,968 bytes end 1,149,284 under xz and 1,755,015 under the sieve.

The Blackmagic Pocket Cinema Camera 6K Pro holds 875 values in the whole image, and 220, 494, 496 and 294 at its four places. Its ranks among each place's own values, with the four tables, take 10,827,301 bytes. The ranks of the whole image take 14,629,633. Each place of a mosaic thus holds a census of its own.

The ranks of each place, over all 40 sets, each decoded and compared:

| | bytes |
|---|---|
| kcr on the image | 458,054,149 |
| the ranks of the whole image and its table | 391,416,714 |
| the ranks of each place and their tables | 385,778,541 |
| the least of the three on each set | 385,578,056 |
| the sieve | 391,122,952 |
| xz -9e | 465,158,744 |

The ranks of each place give the least on 29 sets, the whole ranks on 6 and the image on 5. The least of the three ends 5,544,896 bytes under the sieve and 79,580,688 under xz, and xz ends under it on no set. A rebuild of the scratch coder in the middle of this run cost two sets a count. They are the Apple iPhone 6s Plus and the Autel Model 323. Each ran again alone, and the table holds those runs.

A sieve that knows the mosaic thus needs two readers it lacks. One takes the ranks of each place. The other takes a common step with its exceptions as a lattice of remainders.

## The layout of a point term, five forms (R6)

The clip and impulse readers code their points as four squares. A scratch build of arto takes the layout from a compile-time word, and the 12 sets of the Pi's run went through each form:

| | one row | rows of 64 | squares | rows of 4,096 | a map and a square of values |
|---|---|---|---|---|---|
| adv_impulse, the sieve's end | 1,107,497 | 1,108,068 | 1,108,169 | 1,118,948 | 1,107,783 |
| organoid_l0c0, the clips alone | refused | +978,383 | +1,541,331 | +1,550,743 | +6,288 |
| organoid_l0c0, the impulses alone | refused | +690,522 | +705,007 | +725,026 | +638,150 |
| OBXXXX1A_2frame, the impulses alone | +70,230 | +80,021 | +80,902 | +89,537 | +67,620 |
| adv_mask, the impulses alone | +46,102 | +58,017 | +58,394 | +67,213 | +51,760 |

The squares give the committed counts on 12 of 12 sets, and every restore of every form gives every sample back. No form moves a set's end but adv_impulse's. One row costs the least where it runs. On organoid_l0c0 it asks the pool for a temporary cell of 7,860,727,172 bytes, and the pool of 8 GiB refuses it. The map costs the least where the points crowd: the clips of organoid_l0c0 take 6,288 bytes past their gain, against 1,541,331 as squares. A term that prices the map and rows of 64 and keeps the smaller fits every row of this table.

| check | result |
|---|---|
| the five sensor pieces through arto -N | 5 of 5 restores exact |
| the five pieces through `wide_limbs`, lifted and flat, each decoded | 10 of 10 exact |
| the maps, rests and tables of SAR and depth, each decoded | 10 of 10 exact, and each map and rest gives the piece back |
| the ranks of each place on 40 mosaics, each decoded | 40 of 40 exact |
| the five point forms over the 12 sets | 59 of 60 runs, every restore exact; one row refused on organoid_l0c0 |

## The format of a rank table, measured before the crystal takes it (R6)

The ranks of a wide sample beat its words on TESS. A crystal holds no table today, and a table could take one of
several forms. A scratch program, `rank_format.c`, links arto's own encode, decode and head count. It writes each form
as arto would and counts the bytes of the whole crystal.

| form | what the crystal holds |
|---|---|
| the words | today's form: each 32-bit element as two planes of 16-bit words, the high one first |
| F1 | one crystal: the ranks as one plane, two head words more, and the table's stream after the lanes' stream |
| F3 | two crystals of one shard: the ranks, then the table against the first crystal's head |

The two head words of F1 hold the count of the table's values and the bits of its stream. The table lies in a square,
in one of two layouts: the first value and then each step, or the values themselves. Each lays a 32-bit value out as
two planes of 16-bit words.

| TESS group | the words | F1, steps | F1, values | F3, steps |
|---|---|---|---|---|
| sector 1, camera 1, CCD 1 | 25,369,694 | 10,207,621 | 10,214,665 | 10,207,688 |
| sector 1, camera 3, CCD 2 | 24,431,058 | 10,317,849 | 10,325,093 | 10,317,918 |
| sector 40, camera 2, CCD 4 | 26,573,278 | 10,848,757 | 10,855,141 | 10,848,824 |

F1 with steps costs the least on each group. F3 costs 67 to 69 bytes more, the head and roots of a second crystal. The
steps cost 6,384 to 7,244 bytes less than the values. No step layout fits one plane, since a step of TESS reaches
230,520.

A census of the corpus finds the wide FITS images whose values 16-bit ranks can hold. Four images hold more values
than that, among them a FOC frame of 991,184 values. On the others the scratch program prices the words and the least
form of F1:

| image | samples | values | the words | F1 |
|---|---|---|---|---|
| astropy 1904-66_AZP, float | 36,864 | 28,741 | 114,102 | 104,353 |
| astropy wcs dist, float | 4,096 | 3,871 | 12,941 | 13,191 |
| astropy ie6d07ujq_wcs, HDU 1, float | 2,048 | 79 | 8,048 | 1,607 |
| astropy ie6d07ujq_wcs, HDU 2, float | 2,048 | 60 | 8,332 | 1,539 |
| NASA FGSf64y0106m, int32 | 627,816 | 4,291 | 640,734 | 480,741 |
| NASA FOSy19g0309t, float | 4,128 | 4,116 | 12,197 | 13,779 |
| NASA HRSz0yd020fm, float | 8,000 | 7,992 | 23,313 | 26,023 |
| NASA NICMOS n4hk12010, HDU 5, float | 71,010 | 909 | 73,302 | 37,995 |
| NASA WFPC2ASSN u5780205bx, float | 10,000 | 9,998 | 35,692 | 35,342 |

The ranks win on six images and the words on three. On those three nearly every sample holds a value of its own, and
the table then repeats the image. The least of the two forms takes 710,028 bytes on the nine images, against 928,661 as
words. A float's key turns its bits so that the keys sort as the floats do. A random-groups file of NASA left the
census, since its data are records.

| check | result |
|---|---|
| the words, the ranks and the steps of each image and group, each decoded | 12 of 12 sets, every stream exact |
| the table at each rank against each sample | 12 of 12 sets, 0 samples differ |

The crystal thus takes F1 with steps. The ingest prices the ranks and the words of a wide element and keeps the smaller.

## The rank form in arto, against main, and its costs (R6)

The crystal now takes the rank form that the last entry priced. Head word 13 counts the distinct values of a wide
element, and word 14 holds the bits of the ranks' part. The table's steps follow from the next limb. The lanes stay
the element's words, and the seal holds them in either form. An element of 4 or 8 bytes codes both forms, and the
crystal keeps the smaller. A crystal, a whole image of a shard and a tile of a batch all choose so.

Each set went through main's arto at 29764a26a and through the rank form's build, one run at a time. Each crystal
passed `arto -t`, and `arto -d` wrote each source back byte for byte. The table gives the crystal's bytes. A shard
holds its construction set inside, and a crystal's lies beside it, the same in both builds.

| set | elements | main | the rank form |
|---|---|---|---|
| TESS s0001 1-1, 4 frames | int32 | 7,712,143 to 7,764,227 | 3,878,826 to 3,889,546 |
| TESS s0001 3-2, 4 frames | int32 | 7,551,519 to 7,565,235 | 3,944,646 to 3,954,570 |
| TESS s0040 2-4, 4 frames | int32 | 8,308,467 to 8,341,359 | 4,260,950 to 4,266,194 |
| astropy 1904-66_AZP | float32 | 114,103 | 104,354 |
| astropy wcs dist | float32 | 12,940 | 12,940 |
| astropy ie6d07ujq_wcs, a shard | float32 | 17,355 | 4,122 |
| NASA FGSf64y0106m | int32 | 640,735 | 480,746 |
| NASA FOSy19g0309t | float32 | 12,198 | 12,198 |
| NASA HRSz0yd020fm | float32 | 23,314 | 23,314 |
| NASA NICMOS n4hk12010, a shard | float32 | 533,477 | 498,172 |
| NASA WFPC2ASSN u5780205bx | float32 | 35,693 | 35,343 |
| NASA FOC x38i0101t, 991,184 values | float32 | 3,348,480 | 3,348,480 |
| NASA WFPC2 u5780205r, 159,674 values | float32 | 651,425 | 651,425 |

The 12 TESS frames come to 94,489,132 bytes on main and 48,386,044 in the rank form. The two images of more than
65,536 values keep their words. On the three images of near one value a sample, the words win, and the crystal keeps
them.

Five sets of 16 bits check that nothing else moves:

| set | source | main | the rank form |
|---|---|---|---|
| HST ACS j6la01umq, a shard | 34,344,000 | 15,985,607 | 15,985,607 |
| Keck LRIS 41155 | 9,221,760 | 4,756,795 | 4,756,795 |
| SDSS cube, camcol 1 | 12,810,240 | 3,870,821 | 3,870,821 |
| Sentinel-2 B05 TIFF | 47,586,267 | 23,992,231 | 23,992,231 |
| JWST NIRCam uncal | 100,716,480 | 43,832,498 | 43,832,498 |

Each of the 27 sets writes back byte for byte in both builds.

### The gain against the time

`arto -p` now times a ranks phase: the keys, their sort, each rank and the table, both ways. The lift and the code of
the ranks and the table count in their own phases. One TESS frame, 4,438,608 samples, gives these milliseconds:

| phase | main, encode | rank form, encode | main, decode | rank form, decode |
|---|---|---|---|---|
| lift or lower | 203 | 300 | 219 | 108 |
| code or decode | 2,396 | 3,606 | 2,358 | 1,228 |
| ranks | | 337 | | 28 |
| seal | 256 | 205 | 128 | 102 |
| total | 5,795 | 6,141 | 2,844 | 1,585 |

The encode of the rank form codes the words too, and so it holds both. The ranks' own part is the difference: 97 ms of
lift, 1,210 ms of code and 337 ms of ranks, 1,644 ms in all. The words take 2,599 ms. Where the rank form holds, it is
thus the faster code as well as the smaller.

The keep of the smaller costs the encode 346 ms in all on this frame. The
decode saves 1,259 ms of each read. The frame gives 3,822,597 bytes for those 346 ms.

| transform | order of the work | its gain here |
|---|---|---|
| keys from the words | n p | none of its own; the sort needs them |
| the sort, a count a 16-bit word | n p | gives k = 10,066 values |
| a rank a sample, a search of the keys | n log k | the ranks code in 1,210 ms, the words in 2,396 |
| the table as steps | k | 6,384 to 7,244 bytes under the values (last entry) |
| the decode: the keys from the steps, then a key a rank | k, then n | 28 ms; decode and lower take 1,336 against 2,577 |

Here n counts samples, k distinct values and p planes of 16 bits. Each time is one run on the Pi, and the TESS encodes
of main vary from 5,948 to 8,938 ms across the sweep. The bytes are exact, and the times give an order alone.

### The transforms of this work on the key machine

The key machine runs a straight-line program of exact integer steps, one lane a record (src/cu/engine/prg_sch). A
program proves itself where the host and the device agree word for word. With an index, a lane reads any record of a
member. A sweep's outputs can be the members of the next sweep. Each transform of the sieve and the rank form maps
onto these parts as the table gives. The orders count n samples, k distinct values and p planes of 16 bits.

| transform | its steps on the machine | sweeps | work on the machine | work on the host today |
|---|---|---|---|---|
| a float's key and back | AND of the sign, COMPARE with 0, XOR with the sign plus the flag times the sign less 1 | 1 | n | n |
| a signed top word plus 2^15 | XOR with 0x8000 | 1 | n | n |
| words joined to a key, and split again | PRODUCT by 2^16 and SUM; QUOTIENT and REMAINDER by 2^16 | 1 | n p | n p |
| a quotient and remainder by a common step | QUOTIENT and REMAINDER, then PRODUCT and SUM back | 1 | n | n |
| a CFA place of a sample | LANE, then REMAINDER by the row and by 2 | 1 | n | n |
| a rank to its key, the decode | TABLE of 16 index bits, its entries the table's keys | 1 | n | n |
| a key to its rank, the encode | 16 floors: TABLE of the keys at the place plus 2^j, COMPARE, a selector | 1 | n log k | n log k |
| the table's steps | DIFFERENCE of record i and record i less 1, through the index | 1 | k | k |
| the table's keys from its steps | a sum of record i and record i less 2^j through the index, each sweep on the last | at most 16 | k log k | k |
| the sort of the keys | a network of compare and exchange, each stage a sweep through the index | 276 for TESS | n (log n)^2 | n p |

Every row holds exact integers and runs with no branch. The decode of the rank form is one TABLE step and the turn
of a float, one sweep. The encode's search is one sweep of 16 floors. The table's own work is over k values, at most
65,536.

The sort costs the machine (log n)^2 passes, against p passes of a count on the host. For the 4,438,608 samples
of a TESS frame, that is 276 sweeps against 2 passes. The sort thus stays on the host unless a device run proves
otherwise. The machine lives in the engine, and arto links no engine. These are candidates for the engine's session,
untested.

## What the coder favors: arto -P over the words and the ranks (R6)

A sysadmin or a data scientist can now name what the coder favors. arto's `-P` takes at most one goal and a set of
forms. The goal of size codes each form of the set and keeps the fewest bytes, as the last entry did. The goals of
encode and decode code one form: the one whose coder runs over the fewer lanes.

The words' lanes are the samples' lanes
of 16 bits. The ranks' lanes are a plane of ranks and the table's square. A rule of counts picks the form, and no
clock does. Each run thus writes the same crystal. The words stay where no form of the set holds.

The two goals of speed choose alike while the forms are the words and the ranks. The ranks code and decode faster
wherever they code fewer lanes (the last entry). The forms of the device session will part them: a raw stream encodes
fastest and decodes fastest, yet holds the most bytes.

Each run below wrote its crystal, passed `arto -t`, and wrote its source back byte for byte with `arto -d`. The times
are whole runs of arto on the Pi in milliseconds. The encode holds the read back and the rebuild that check the crystal.

| set | -P | bytes | kept | encode | decode |
|---|---|---|---|---|---|
| TESS s0001 1-1, int32 | none | 3,889,546 | ranks | 6,764 | 1,734 |
| | size | 3,889,546 | ranks | 6,428 | 1,667 |
| | words | 7,712,143 | words | 6,003 | 2,993 |
| | ranks | 3,889,546 | ranks | 3,575 | 1,592 |
| | encode | 3,889,546 | ranks | 3,461 | 1,581 |
| | decode | 3,889,546 | ranks | 3,482 | 1,559 |
| | decode,words | 7,712,143 | words | 5,685 | 2,816 |
| | size,ranks | 3,889,546 | ranks | 3,488 | 1,561 |
| NASA FOSy19g0309t, float32 | none | 12,198 | words | 107 | 6 |
| | ranks | 13,780 | ranks | 89 | 9 |
| | decode | 12,198 | words | 84 | 6 |
| | size,ranks | 13,780 | ranks | 90 | 9 |
| NASA NICMOS n4hk12010, a shard | none | 498,172 | both | 565 | 164 |
| | words | 533,477 | words | 561 | 171 |
| | decode | 498,172 | both | 546 | 165 |
| Keck LRIS 41155, 16 bits | none | 4,756,795 | words | 3,344 | 1,650 |
| | ranks | 4,756,795 | words | 3,274 | 1,649 |
| | decode | 4,756,795 | words | 3,292 | 1,628 |
| TESS s0040 2-4, tiles under -M 64000000 | none | 4,281,264 | ranks | 7,266 | 1,802 |
| | words | 8,320,236 | words | 6,703 | 3,212 |
| | decode | 4,281,264 | ranks | 4,139 | 1,803 |

The goals of speed keep the bytes of size on these sets and nearly halve the encode of TESS: 3,461 ms against 6,764.
They skip the code of the form they do not keep. On FOS the rule picks the words: its ranks code 12,578 lanes, and its
words 8,256. A set of the ranks alone forces them there, and the crystal grows 1,582 bytes.

A 16-bit set holds no ranks
and keeps its words under any `-P`. A shard keeps a form for each image. NICMOS kept the ranks where they hold and the
words elsewhere.

`-P speed` and `-P size,decode` each stop arto with its usage, exit 2, before any file. The tiles of the host go
through the whole-image path, which codes only the forms chosen. A batch of tiles on the device codes the words first,
whatever the goal. No run here tested its choice, and the device session holds that run.

## The words in four forms, the byte form in blocks, and a tree matcher (host)

The words of a crystal take the least of four forms (kcr.h): the tower's code, the flat code, the byte coder and the
raw bytes. Bits 8 to 15 of the head's basis word name the form. A form other than the tower stays only where it saves
more than the 2 bytes of its name. A crystal of a rule keeps the tower, and a crystal of ranks keeps its own form.

The forms join the set of `-P` as `words`, `flat`, `bytes` and `raw`, beside `ranks`. The size codes each form of the
set and keeps the least. The words take their least form first, and then the ranks weigh against it. Under `encode`
and `decode` the words keep the tower's code. The other three forms code there only where the set names no `words`.

The byte coder cuts the samples' bytes into blocks of 2 MiB. Each block has a matcher and a model of its own, and the
workers of kcr's ring code the blocks side by side. The lengths of the blocks but the last go first. The size of a
block is part of the form. The bench deps/arto/utils/bench/kcr_growth gives the bytes and the ms of the byte form at each size:

| set | one block | 4 MiB | 2 MiB | 1 MiB |
|---|---|---|---|---|
| sdss_cube | 4,728,178 in 14,300 ms | 4,730,378 in 4,960 ms | 4,732,247 in 2,437 ms | 4,735,868 in 2,313 ms |
| hst_acs | 56,470,725 in 91,200 ms | 56,518,022 in 12,346 ms | 56,552,456 in 11,548 ms | 56,609,206 in 11,127 ms |
| keck_lris | 26,198,744 in 6,700 ms | 26,253,121 | 26,295,849 in 747 ms | 26,357,682 in 619 ms |
| adv_tile | 204,236 | 212,065 | 224,933 | 245,261 |
| adv_palette | 1,357,428 | 1,365,484 | 1,375,931 | 1,393,084 |

Blocks of 2 MiB keep the time of blocks of 1 MiB and lose less. The byte form of hst_acs grows 81,731 bytes over one
block. It still takes 802,076 bytes fewer than the crystal, and it stays the least form of the four.

The matcher of the byte coder finds at each place the longest match in the window of 32,768 bytes, and the nearest of the
longest. The parse puts each place before the find into the tables, and no other. The answer of a find thus depends on
the input alone, and any matcher with the same answer gives the same tokens.

A chain walks each earlier place of a key in the window. On noisy samples most keys have long chains, and the walk takes
the time. A binary tree of each key holds the same places in the order of their bytes, the nearest at the top. Its find
reads one path, and the nearest of the longest lies on that path. The byte coder takes the tree.

The matcher of deflate takes the chain with a bound of 64 places. An insert into a chain is one store, and an insert
into a tree is a whole find. The parse of an image thus searches only where a token starts.

A match of 3 or 4 bytes
pays on art of few colors, and costs more than its bytes on noisy pixels. Each block of 65,536 tokens thus has two
token lists from the one search. The first keeps each match, and the second keeps the matches of 5 bytes or more.
In the second, a match takes back the bytes before it that agree at its distance. The block takes the list of fewer
bits, with the bits of its code tables in the count.

| set | matches of 5 bytes or more alone | the lesser of two lists a block |
|---|---|---|
| 17 pages of 2,048 by 2,048 pixels of a baked skeleton | 48,271,748 | 48,214,586 |
| one page of flat art | 178,922 | 158,968 |

The 17 pages take 49,470,491 bytes with the tree.

The bench gives the byte form with each matcher, on the 5960X:

| set | bytes, chain and tree | chain | tree |
|---|---|---|---|
| organoid_l0c0 | 41,290,886 | 59,198 ms | 6,554 ms |
| hst_acs | 56,552,456 | 12,268 ms | 4,003 ms |
| sdss_cube | 4,732,247 | 2,807 ms | 453 ms |
| keck_lris | 26,295,849 | 797 ms | 961 ms |
| OBXXXX1A_2frame | 56,027 | 300 ms | 742 ms |
| adv_labels | 119,153 | 55 ms | 1,169 ms |
| adv_checker | 30,270 | 23 ms | 149 ms |
| adv_stripes | 31,730 | 34 ms | 92 ms |
| adv_palette | 1,375,931 | 132 ms | 258 ms |
| adv_tile | 224,933 | 27 ms | 114 ms |

Each set gives the same bytes with each matcher. The tree cuts the noisy sets by 3 to 9 times. It slows the small sets
of repeats, adv_labels the most, by 1,114 ms. The tree takes two links a place over a ring of twice the window, 1 MiB a
work against the chain's 256 KiB.

Host arto over the six files, -M 50327272. Each crystal is the device's to the byte:

| file | bytes | encode | test | root |
|---|---|---|---|---|
| SDSS cube | 3,879,266 | 8.55 s | 1.47 s | dbd486cf71ef1e0c |
| Keck LRIS | 4,764,993 | 6.86 s | 1.50 s | 268a435a6214c32d |
| HST ACS | 16,005,738 | 33.73 s | 6.28 s | c00ece42b7d59783 |
| JWST NIRCam | 44,026,069 | 91.61 s | 14.24 s | f89345f63df8674a |
| Sentinel-2 B05 | 24,051,961 | 42.94 s | 10.76 s | 9ac18d485eb54fc1 |
| Sentinel-2 B8A | 23,968,787 | 43.00 s | 10.75 s | 4db01517d1920f59 |

The bytes are those of the entries above, and the tower stays on each file. The roots differ from those entries. The
seal's sample words hold the ranks and the rank bits (kcr.h). Each stream is the same to the byte, and only the four
digests of each crystal differ. On the SDSS cube the flat form takes 3,668 ms and the byte form 1,652 ms of 8,386.

| check | result |
|---|---|
| the bench over ten stacks, the chain and the tree | the same bytes on 10 of 10 |
| engine_codec_test | 7 checks, 0 failed |

## The words in four forms on the device, and the zarr tiles (device)

The device's batch of tiles codes the words on the device, then each tile's forms on the host, one tile after another.
A tile of the organoid zarr holds 1 x 4 x 389 x 610 lanes, 1,898,320 bytes, under one block of the byte form. Each tile
thus codes its bytes on one worker. Device arto on the organoid zarr, -M 50327272, with `-p`:

| phase | chain | tree |
|---|---|---|
| code | 20,460 ms | 20,609 ms |
| flat | 134,003 ms | 118,963 ms |
| bytes | 1,424,782 ms | 122,317 ms |
| decode | 44,548 ms | 37,789 ms |
| total | 1,641,613 ms | 313,639 ms |

Both runs write 79,722,596 bytes of crystals, as words, as flat and as bytes. The zarr check gives a shard of 79,729,862
bytes, encode in 365,298 ms, `-t` in 27,910 ms and `-d` in 28,307 ms. The store comes back byte for byte, root
f536e24265c5d583. The tower alone gives a shard of 79,947,912 bytes in 52.7 s. The forms thus save 218,050 bytes, and
the encode takes 6.9 times as long.

Device arto over the six files, -M 50327272, with the device free:

| file | bytes | encode | test | root |
|---|---|---|---|---|
| SDSS cube | 3,879,266 | 9.55 s | 0.83 s | dbd486cf71ef1e0c |
| Keck LRIS | 4,764,993 | 6.76 s | 0.84 s | 268a435a6214c32d |
| HST ACS | 16,005,738 | 25.77 s | 2.20 s | c00ece42b7d59783 |
| JWST NIRCam | 44,026,069 | 89.71 s | 3.58 s | f89345f63df8674a |
| Sentinel-2 B05 | 24,051,961 | 38.91 s | 4.33 s | 9ac18d485eb54fc1 |
| Sentinel-2 B8A | 23,968,787 | 37.92 s | 4.39 s | 4db01517d1920f59 |

The SDSS cube takes 9.55 s here and 8.55 s on the host. Two more runs of each, in turn, give the host 8,386 and 8,538 ms
and the device 8,120 and 8,503 ms. The flat form and the byte form run on the host's cores in each build, and they take
5.3 to 6.0 s of the 8.5.

Ten stacks through device arto, each written, then `arto -t`:

| set | bytes | kept | flat | bytes form |
|---|---|---|---|---|
| adv_tile | 225,101 | bytes | 2,027 ms | 110 ms |
| adv_noise16 | 8,388,774 | raw | 2,445 ms | 619 ms |
| adv_noise12 | 6,306,746 | flat | 1,565 ms | 508 ms |
| adv_mask | 14,233 | flat | 653 ms | 520 ms |
| MR-MONO2-8-16x-heart | 368,322 | flat | 998 ms | 1,017 ms |
| adv_stripes | 31,897 | bytes | 1,844 ms | 102 ms |
| OBXXXX1A_2frame | 56,193 | bytes | 309 ms | 779 ms |
| adv_palette | 1,376,098 | bytes | 1,688 ms | 320 ms |
| adv_checker | 30,437 | bytes | 973 ms | 127 ms |
| adv_labels | 119,321 | bytes | 1,647 ms | 1,824 ms |

Each crystal passes `arto -t`.

Two raw frames of TESS, int32, through device arto with each `-P`. The frame of s0040 goes as tiles under -M 64000000,
through the device's batch of a grid. The frame of s0001 goes whole under -M 1073741824. Each crystal passes `arto -t`,
and `arto -d` writes its FITS file back byte for byte. The encode is the whole run of arto, and the check is `-t` and
`-d` together:

| set | -P | bytes | kept | encode | check |
|---|---|---|---|---|---|
| TESS s0040 2-4, tiles | none | 4,281,264 | ranks | 21,049 ms | 6,095 ms |
| | words | 8,320,236 | words | 4,278 ms | 7,615 ms |
| | decode | 4,281,264 | ranks | 5,370 ms | 4,853 ms |
| | encode | 4,281,264 | ranks | 5,533 ms | 4,800 ms |
| | ranks | 4,281,264 | ranks | 5,733 ms | 5,447 ms |
| | size,flat,bytes | 6,298,346 | bytes | 18,582 ms | 5,023 ms |
| TESS s0001 1-1, whole | none | 3,889,546 | ranks | 12,188 ms | 2,666 ms |
| | words | 7,712,143 | words | 3,149 ms | 3,685 ms |
| | decode | 3,889,546 | ranks | 2,369 ms | 2,579 ms |

The bytes are those of the Pi to the byte. The batch keeps the ranks under each goal of speed, and their crystals
decode. The size over every form takes 21,049 ms on the tiles against 5,370 for `-P decode`. The flat and byte forms
of the words take the difference, and the ranks still beat them. The byte form of the words takes 6,298,346 bytes
against 8,320,236 for the tower. The four forms do not yet apply to the ranks' lanes, as a stream of ranks keeps a basis
of 0.

Status: measured.

## The sieve reads the sites of the mosaic: ranks at each site, and a step with its remainders (R6)

The entry on the 40 camera raws asked for two readers. One takes the ranks of each site of the mosaic, each site with
a table of its own. The other takes a common step with its exceptions as a lattice of remainders. Both are now in
arto -N, and the noise catalog's calls take them.

The calls of the ranks and the step in the catalog take the side of the mosaic. The side 1 makes one site of the
whole field, as before. The side 2 gives the four sites of a Bayer mosaic. A site holds the samples whose row and column
leave the same remainders by the side.

The step with its remainders splits each sample less the least into its quotient by the step and its remainder. The
field keeps the quotients, and the remainders form a lattice of the field's extent. The reader takes the greatest
step among the four sites. Where that is no more than the step of the whole field, the step's own reader takes it.

Scales.lean proves both strips. `site_lt` holds each site below side times side. `site_rank_restore_strip` restores
the ranks at a site from its own table. `remainder_restore_strip` restores a sample from its quotient and remainder, on
the grid or off it. `remainder_lt` and `remainder_quotient_le` keep both parts in the lane. The kernel checks each
theorem, with no sorry.

The C test adds a mosaic of two frames of 3 by 3 samples, with one site off the step of the
others. Its 66 cases pass, and the C table still equals the Lean's 38 rows.

The runs below took a build of 04a85dfda with the two readers. That build prices each crystal by the tower alone. The
40 mosaics ran on the Pi, one run at a time. Every exit is 0, and 40 of 40 restores give every sample back.

| | bytes |
|---|---|
| kcr alone | 458,060,420 |
| the sieve before | 391,122,952 |
| the sieve with the two readers | 384,911,021 |
| the scratch least of three, no heads priced | 385,578,056 |
| xz -9e | 465,158,744 |

The sieve gains 6,211,931 bytes. It ends lower on 26 sets and the same on 14, and higher on none. It ends under xz on
all 40, where xz won two sets before. The ranks at each site are the first term kept on 24 sets.

| set | the sieve before | now | xz -9e |
|---|---|---|---|
| HUAWEI VOG-L29 | 6,899,983 | 5,123,149 | 6,294,252 |
| Blackmagic Pocket Cinema Camera 6K Pro | 14,629,827 | 10,827,187 | 14,580,564 |
| Nikon D80 | 7,051,127 | 6,941,423 | 9,219,340 |
| Leica M8 | 5,128,609 | 5,075,233 | 6,630,852 |
| Blackmagic Micro Cinema Camera | 1,816,175 | 1,791,971 | 2,675,476 |
| Fujifilm X100S | 17,507,583 | 17,499,637 | 19,298,888 |

On the HUAWEI the step with its remainders comes first. Its quotients take 4,963,331 bytes and its remainders 181,954.
The scratch coder took 4,963,173 and 181,795. Each gap is the head of a crystal, which the sieve prices. The ranks at
each site then save 22,136 bytes more. The Fujifilm X100S kept no term before and now keeps the ranks at its sites.

On 18 sets the sieve ends 17 to 526 bytes above the scratch least of three. On 11 of them the excess is no more than
the head of the rest's crystal, 154 to 163 bytes. The sieve also pays a crystal for each term's table, head and all,
and 8 bytes for each count. The scratch priced neither.

The KanDao QooCam shows one more cost. Its rest takes 10,330,727 bytes against the scratch's 10,330,572, the head's 155.
Its table takes 1,089 bytes against 718. The sieve prices a table as its sorted values. The scratch priced the steps
between them, the form that the crystal's rank table takes. A sieve table of steps is thus open.

The 31 sets of the sieve's earlier runs ran again on the same build. The device host's run of the two-pass sieve is
the count before. kcr's count equals the device host's on all 31. Each restore gives every sample back. The sieve ends lower on 4
sets and the same on 27, and higher on none.

| set | the sieve before | now |
|---|---|---|
| adv_tile | 6,167,620 | 5,116,740 |
| hst_acs | 56,700,954 | 56,408,070 |
| keck_lris | 22,231,593 | 22,026,665 |
| adv_checker | 865 | 435 |
| the 31 sets | 707,320,348 | 705,771,226 |

The ranks at each site come first on HST ACS and Keck LRIS. Neither camera holds a color mosaic. A guess, untested:
their even and odd rows or columns pass through readouts of their own.

The guess fails its test of 22 December ("Seven noise categories and the readout of a detector").

Commit 2bfa2db14 of the device session changed the price of the sieve. Each crystal now takes the least of the words'
four forms: the tower, flat, the byte coder and raw. On that build the HUAWEI ends at 5,037,384 bytes against 5,123,149.
Its remainders take 96,189 bytes against 181,954, and the rest stays the same. The run took 76 s of wall time against
31 s. The 71 sets run again on that build next.

## The byte forms of a batch on the ring beside its flat forms (device)

The device's batch of tiles codes the forms of the words in two passes. In the first pass, the workers of kcr's ring
code the byte form of each tile of the batch. Meanwhile the thread of the call codes the flat form of each tile. The
byte forms wait in one cell until the second pass. That pass weighs them and the raw form against the kept stream, then
seals each tile.

The format and the bytes do not change. Under a goal of speed the pass does not run, as the tower form alone codes.

Device arto on the organoid zarr, -M 50327272, with `-p`:

| phase | one tile after another | the bytes beside the flat |
|---|---|---|
| code | 20,609 ms | 16,743 ms |
| flat | 118,963 ms | 87,338 ms |
| bytes | 122,317 ms | 8,830 ms |
| decode | 37,789 ms | 16,494 ms |
| total | 313,639 ms | 152,940 ms |

In the second column the bytes phase is the wait for the ring after the last flat form. The zarr check gives a shard of
79,729,862 bytes, root f536e24265c5d583. The encode takes 171,945 ms, `-t` 33,802 ms and `-d` 34,855 ms. The store
comes back byte for byte.

Device arto over the six files, -M 50327272:

| file | bytes | encode | test | root |
|---|---|---|---|---|
| SDSS cube | 3,879,266 | 6.27 s | 0.77 s | dbd486cf71ef1e0c |
| Keck LRIS | 4,764,993 | 5.10 s | 0.78 s | 268a435a6214c32d |
| HST ACS | 16,005,738 | 15.34 s | 1.68 s | c00ece42b7d59783 |
| JWST NIRCam | 44,026,069 | 62.93 s | 3.87 s | f89345f63df8674a |
| Sentinel-2 B05 | 24,051,961 | 29.72 s | 4.43 s | 9ac18d485eb54fc1 |
| Sentinel-2 B8A | 23,968,787 | 31.76 s | 4.78 s | 4db01517d1920f59 |

The SDSS cube through host arto and device arto in turn, three rounds each, with `-p`:

| round | host | device | host flat | host bytes | device flat | device bytes |
|---|---|---|---|---|---|---|
| 1 | 13,088 ms | 9,050 ms | 5,422 ms | 2,710 ms | 6,275 ms | 1 ms |
| 2 | 9,052 ms | 5,694 ms | 4,181 ms | 1,666 ms | 3,525 ms | 0 ms |
| 3 | 8,919 ms | 5,736 ms | 4,068 ms | 1,654 ms | 3,524 ms | 1 ms |

The device's byte form ends inside its flat form. The host codes them one after the other.

Ten stacks through device arto, each written, then `arto -t`. Each gives the bytes and the kept form of the
section above. The bytes column is the wait for the ring after the last flat form:

| set | bytes | kept | flat | bytes |
|---|---|---|---|---|
| adv_tile | 225,101 | bytes | 1,818 ms | 97 ms |
| adv_noise16 | 8,388,774 | raw | 1,725 ms | 337 ms |
| adv_noise12 | 6,306,746 | flat | 1,367 ms | 275 ms |
| adv_mask | 14,233 | flat | 388 ms | 320 ms |
| MR-MONO2-8-16x-heart | 368,322 | flat | 661 ms | 414 ms |
| adv_stripes | 31,897 | bytes | 1,907 ms | 74 ms |
| OBXXXX1A_2frame | 56,193 | bytes | 273 ms | 676 ms |
| adv_palette | 1,376,098 | bytes | 1,816 ms | 246 ms |
| adv_checker | 30,437 | bytes | 996 ms | 134 ms |
| adv_labels | 119,321 | bytes | 1,617 ms | 1,470 ms |

The two TESS frames through device arto with each `-P`, at the budgets of the section above. Each crystal passes `arto -t`, and `arto -d` writes
its FITS file back byte for byte:

| set | -P | bytes | kept | encode | check |
|---|---|---|---|---|---|
| TESS s0040 2-4, tiles | none | 4,281,264 | ranks | 12,455 ms | 3,906 ms |
| | words | 8,320,236 | words | 4,535 ms | 6,571 ms |
| | decode | 4,281,264 | ranks | 5,388 ms | 4,958 ms |
| | encode | 4,281,264 | ranks | 5,421 ms | 4,250 ms |
| | ranks | 4,281,264 | ranks | 5,358 ms | 4,257 ms |
| | size,flat,bytes | 6,298,346 | bytes | 8,698 ms | 3,154 ms |
| TESS s0001 1-1, whole | none | 3,889,546 | ranks | 9,644 ms | 2,159 ms |
| | words | 7,712,143 | words | 2,745 ms | 3,790 ms |
| | decode | 3,889,546 | ranks | 2,259 ms | 2,502 ms |

The size over every form on the tiles takes 12,455 ms against 21,049 for one tile after another. The engine's codec
test passes its 7 checks.

Status: measured. The zarr's flat forms set its time, at 87 s of 153. They code on one thread.

## The byte form in blocks behind one call (host)

The host codes a whole crystal or a part of a shard one at a time. Its byte form runs on the ring with the caller among
the workers. Host arto over the six files, -M 50327272, gives the device's crystals, sizes and roots. A second load took
about a third of this machine's CPU in this run. The times thus show the bytes and not the speed:

| file | bytes | root |
|---|---|---|
| SDSS cube | 3,879,266 | dbd486cf71ef1e0c |
| Keck LRIS | 4,764,993 | 268a435a6214c32d |
| HST ACS | 16,005,738 | c00ece42b7d59783 |
| JWST NIRCam | 44,026,069 | f89345f63df8674a |
| Sentinel-2 B05 | 24,051,961 | 9ac18d485eb54fc1 |
| Sentinel-2 B8A | 23,968,787 | 4db01517d1920f59 |

Status: measured. The host's byte form waits for its flat form in each crystal.

## The formula catalog in Lean, the tower's step, and the range coder (host)

The noise catalog's Lean now holds a model of each formula that the sieve reads. A formula joins the catalog as a value
of `Formula`, and its fields are its proofs:

- `strip_valid`: the strip keeps the lattice valid and of its extent.
- `restore_strip`: the restore of the strip gives the lattice back. This is the bijection.
- `read_strips`: the strip takes each term that its own reader reads.
- `witness_takes`: a lattice where the strip changes the field, checked by `decide`.

`Efficacy` names a measure and a hypothesis, and proves that the strip never raises the measure there. The ten readers
of `arto_sieve_readers[]` are formulas. `Integrated.lean` proves the sieve over any formulas, in any order, at any price
that reads the sieve's state. It ends at a valid rest whose restore gives the source back.

`Arto.lean` adds arto's two passes. Its count is the start, or the bytes of the kept terms plus the rest's.
`Hypotheses.lean` checks the catalog against `noise_catalog_rows`. The eight categories that no reader reads stay listed there.

| file | what it proves |
|---|---|
| Formulas/Term.lean | the mean image, the row and column bands, the level of each frame |
| Formulas/Scales.lean | the common step, the step with remainders, the ranks, the ranks at each site |
| Formulas/Points.lean | the clips and the impulses; the 48-bit gaps of the points restore |
| Tower.lean | the 5/3 step's inverse for each line of 2 values or more; the floor plan |
| Range.lean | kcr's range coder gives back every decision |

Each theorem rests on propext, Quot.sound and Classical.choice at most, and no file holds `sorry`. The C checks hold
the models to the code:

| check | rows | result |
|---|---|---|
| noise_catalog_test | Term.lean's and Points.lean's rows | 73 ok, 38 of 38 catalog rows equal |
| tower_lifting_check | the line 3, 7, 4, 9, 5 lifts to 5, 6, 8, 4, 5; each length 2 to 257 | 7 checks, 0 failed |
| kcr_range_check | 64 walks of 65,536 decisions; 581 carries into a run of 0xFF | 8 checks, 0 failed |

Two findings came out of the proofs. A line of one value makes the tower's step read the place past the line. Each
caller skips an extent below 2, and `forward_reads_past_one` shows that the skip guards it. The floor plan's
`(extent + 1ULL) / 2ULL` wraps at 2^64 - 1. No buffer of that extent exists, and `step.count` wraps first.

Range.lean checks in 5 s on the device host, and `lake build` takes it in 5.5 s. `decode_encode` rests on propext,
Quot.sound and Classical.choice. Two rules keep its check small. An `omega` sees no bound where a term times 2^32 stands
on both sides, and a lemma such as `shift_run_bound` cancels those terms first. A proof never asks the kernel to
unfold `closeLow` with its fuel of 32, or to compare two values of `Enc` by `rfl`.

Status: the kernel checks the catalog, the tower and the range coder, and all three are on main.

## Four sensor sources against xz and zstd (device)

Device arto codes three of the four sensor sources. Each run writes the crystal with `-p`, then runs `arto -t` and
`arto -d`. Each source comes back byte for byte. xz runs at `-9e -T1` and zstd at `-19 --long=27`, each over the raw
samples. The EM movie is in the host section below.

| source | samples | xz | zstd | arto -P size | kept |
|---|---|---|---|---|---|
| depth piece, 64 × 480 × 640, 16 bits, 528 values | 39,321,600 | 3,700,452 | 4,147,008 | 4,904,254 | bytes |
| TESS cube, 4 × 2078 × 2136, 32 bits, 15,724 values | 71,017,728 | 18,667,108 | 21,166,960 | 10,372,260 | ranks |
| SAR scene, 16001 × 16001, 8 bits | 256,032,001 | 134,550,316 | 142,626,639 | 124,660,216 | flat |

On the depth piece, xz and zstd both code smaller than arto. The byte form keeps the depth piece. Its matcher looks back
32 KiB, and one frame holds 614,400 bytes.

The reach to the frame before is a small part of the gap. Each frame
alone takes 3,912,876 bytes under xz. The piece takes 4,479,740 bytes under zstd at a window of 32 KiB. The table
gives xz at a dictionary of 32 KiB, with one part of LZMA changed in each row:

| xz -9e, dictionary 32 KiB | bytes |
|---|---|
| as it is | 3,839,365 |
| the greedy parse of fast mode | 4,550,662 |
| no byte before in the literal context (lc=0) | 3,839,359 |
| no position in the contexts (pb=0, lp=0) | 3,875,829 |
| the position of a 16-bit word (pb=1, lp=1) | 3,832,352 |
| a dictionary of 64 MiB | 3,699,816 |

The parse holds most of the gap. LZMA's normal mode prices each token in its model and picks the cheapest path. The byte
form of kcr takes the lazy parse of the deflate matcher, which looks one place ahead.

`-P size` against `-P decode`. The encode is the time of the whole run, and `-d` writes the source again:

| source | -P | bytes | kept | encode | -t | -d |
|---|---|---|---|---|---|---|
| depth piece, .stack | size | 4,904,254 | bytes | 14,961 ms | 424 ms | no bridge |
| depth piece, .stack | decode | 13,105,792 | words | 5,927 ms | 3,029 ms | no bridge |
| depth piece, TIFF | size | 4,904,903 | bytes | 16,950 ms | 494 ms | 711 ms |
| depth piece, TIFF | decode | 13,106,441 | words | 6,531 ms | 3,208 ms | 3,417 ms |
| TESS cube | size | 10,372,260 | ranks | 49,480 ms | 4,050 ms | 8,911 ms |
| TESS cube | decode | 10,372,260 | ranks | 15,264 ms | 4,085 ms | 8,055 ms |
| SAR scene | size | 124,660,216 | flat | 221,857 ms | 106,937 ms | 70,994 ms |
| SAR scene | decode | 182,902,797 | words | 68,409 ms | 60,798 ms | 59,322 ms |

The TIFF adds a construction set of 649 bytes to the crystal of the depth piece. The .stack format has no bridge for
`-d`. The TIFF holds the same samples and carries the byte round trip. The ranks keep the TESS cube under both goals.

The phases of `-P size`:

| source | lift | code | flat | bytes | decode | ranks | total |
|---|---|---|---|---|---|---|---|
| depth piece, .stack | 103 ms | 2,841 ms | 9,392 ms | 2,208 ms | 132 ms | 0 ms | 14,828 ms |
| TESS cube | 272 ms | 10,673 ms | 29,425 ms | 1,899 ms | 3,473 ms | 1,208 ms | 49,351 ms |
| SAR scene | 1,143 ms | 35,358 ms | 89,150 ms | 321 ms | 87,517 ms | 0 ms | 221,649 ms |

The TESS cube and the SAR scene run at -M 50327272. The SAR scene is a TIFF of tiles of 512 × 512. arto does not cut a
.stack source or a TIFF of many pages into tiles. Each needs a budget over its whole working set. The depth piece runs at
-M 268435456, and at -M 50327272 it asks a cell of 78.6 MB from a pool of 64 MB.

The EM movie does not code on the device:

| -M | result |
|---|---|
| 16 GiB | after a lift of 97 s, a cell of 3.58 GB, with 2.85 GB between the tiers |
| 24 GiB | a commit of 48.4 GB and a working set of 29.7 GB, with no output in 21 min, then a stop |
| 32 GiB | the TIFF reader does not read the file |

`entry_memory_budget` declares the pool of the device at -M less the staging region. `platform_device_storage_taken`
takes that pool from the system one time. MMgr takes each cell of the device from it. -M also bounds the host
pool, which holds the staging region. The commit thus counts two pools of about -M each, and it reaches about twice
-M. A guess, untested: past the 8 GB of the card, the system backs the pool of the device with its own memory.

The sieve on the device takes the depth piece in 104.9 s, and no term pays. The crystal of kcr takes 4,904,246 bytes:

| reader | term | rest | in all |
|---|---|---|---|
| the mean image | 217,132 | 14,482,407 | 14,699,539 |
| the row bands | 26,011 | 7,302,042 | 7,328,053 |
| the column bands | 37,099 | 14,465,339 | 14,502,438 |
| the level of each frame | 241 | 5,002,946 | 5,003,187 |
| the common step | no term | | |
| the ranks of the values | 400 | 4,956,874 | 4,957,274 |
| the clipped samples | no term | | |
| the impulses | no term | | |

The restore gives 19,660,800 of 19,660,800 samples back. The sieve on the device has a pool of 256 MiB. The SAR scene
asks a cell of 1,024,128,004 bytes there, and host arto runs its sieve.

xz and zstd over each crystal. Each output is larger than its crystal:

| crystal | bytes | xz | zstd |
|---|---|---|---|
| depth piece, size | 4,904,254 | 4,904,560 | 4,904,381 |
| depth piece, decode | 13,105,792 | 13,106,504 | 13,106,106 |
| TESS cube | 10,372,260 | 10,372,840 | 10,372,514 |
| SAR scene, size | 124,660,216 | 124,666,452 | 124,663,086 |
| SAR scene, decode | 182,902,797 | 182,911,916 | 182,906,999 |

Status: measured.

## Four sensor sources against xz and zstd (host)

Host arto codes the EM movie: 76 × 4092 × 5760, 8 bits, 231 values, at -M 16 GiB with `-a tyx`. Its working set
reaches about 12.3 GB. xz and zstd run as in the device section. The bytes of arto count the crystal and its
construction set.

| source | samples | xz | zstd | arto -P size | kept |
|---|---|---|---|---|---|
| EM movie | 1,791,313,920 | 300,915,768 | 302,729,382 | 275,385,191 | flat |

| -P | bytes | kept | encode | -t | -d |
|---|---|---|---|---|---|
| size | 275,385,191 | flat | 753,691 ms | 187,458 ms | 205,160 ms |
| decode | 428,181,317 | words | 497,387 ms | 197,506 ms | 209,494 ms |

The phases of `-P size`: lift 58,153 ms, code 137,293 ms, flat 141,602 ms, bytes 198,474 ms, decode 151,186 ms,
total 750,168 ms. The movie comes back byte for byte under both goals.

The sieve on host arto. No term pays on either source, and each restore gives every sample back. The SAR scene runs
with the default pool. The EM movie runs at -M 24 GiB in 4,272 s, and at -M 16 GiB it asks a cell of 7.17 GB.

| reader | SAR term | SAR in all | EM term | EM in all |
|---|---|---|---|---|
| the mean image | 124,141,809 | 124,142,217 | 1,931,048 | 409,199,291 |
| the row bands | 2,351 | 147,431,762 | 164 | 374,211,783 |
| the column bands | 2,215 | 151,325,534 | 337 | 283,259,128 |
| the level of each frame | 156 | 124,300,243 | 152 | 275,384,575 |
| the common step | 4 | 124,300,091 | no term | |
| the ranks of the values | 175 | 124,300,262 | 188 | 275,384,735 |
| the clipped samples | 4,927 | 124,146,738 | no term | |
| the impulses | 5,602,646 | 129,844,581 | 138,009 | 275,414,536 |

The crystal of kcr takes 124,141,807 bytes for the SAR scene and 275,384,423 for the EM movie. On the EM movie the
impulses leave a rest of 275,276,527 bytes, and their term of 138,009 bytes costs more than that saves.

xz and zstd over each crystal of the movie. Each output is larger than its crystal:

| crystal | bytes | xz | zstd |
|---|---|---|---|
| size | 275,384,431 | 275,398,128 | 275,390,751 |
| decode | 428,180,557 | 428,201,820 | 428,190,372 |

Status: measured.

## The sieve over the least of four forms (host)

arto -N ran on the build of 2bfa2db14, with the readers of the sites. Each crystal of the sieve now takes the least of
the words' four forms. They are the tower's code, the flat code, the byte coder and the raw bytes. The same 71 sets ran as
under the readers of the sites, one at a time on the Pi. Each restore gives every sample back, and each run exits 0.

| sets | start, sites | start, four forms | end, sites | end, four forms | end, change |
|---|---|---|---|---|---|
| 40 camera raws | 458,060,420 | 440,796,376 | 384,911,021 | 384,853,376 | -57,645 |
| 31 earlier sets | 729,060,766 | 707,948,467 | 705,771,226 | 688,461,150 | -17,310,076 |

On the camera raws the four forms cut the start by 17,264,044 bytes, but the end moves by 57,645 alone. The ranks at
each site already took what the other forms take. On the earlier sets the gain of the forms passes through the sieve.
No earlier set grows. 12 sets end lower, and 19 end the same.

| set | end, sites | end, four forms | change | kept, four forms |
|---|---|---|---|---|
| hst_acs | 56,408,070 | 48,503,529 | -7,904,541 | the ranks at each site |
| adv_tile | 5,116,740 | 220,370 | -4,896,370 | the ranks at each site |
| adv_palette | 5,063,195 | 1,376,090 | -3,687,105 | none |
| adv_labels | 528,123 | 114,801 | -413,322 | the ranks of the values |
| adv_noise16 | 8,581,987 | 8,388,766 | -193,221 | none |
| adv_noise12 | 6,479,659 | 6,306,738 | -172,921 | none |
| sdss_cube | 3,856,124 | 3,823,175 | -32,949 | the level of each frame |
| adv_mask | 20,998 | 14,225 | -6,773 | none |
| adv_impulse | 1,108,169 | 1,105,612 | -2,557 | the clipped samples |
| adv_stripes | 4,656 | 4,442 | -214 | the row bands |
| adv_checker | 435 | 381 | -54 | the ranks at each site |
| adv_constant | 241 | 192 | -49 | the common step |

On adv_palette the ranks of the values no longer pay. The start in its least form takes 1,376,090 bytes, and the
ranks with their rest take 1,379,502. On sdss_cube the ranks of the values pay no more after the level of each frame.

Three camera raws change. On the HUAWEI VOG-L29 the term of the step with its remainders falls from 181,954 bytes to
96,189. The term's own crystal takes its least form too. The set ends 85,765 bytes lower. Two sets grow, by a fault of
the first pass:

| set | end, sites | end, four forms | change | lost |
|---|---|---|---|---|
| FIMI X8SE | 5,547,321 | 5,551,695 | +4,374 | the row bands after the ranks at each site |
| Leica M8 | 5,075,233 | 5,098,979 | +23,746 | the row bands after the ranks at each site |

Under the readers of the sites, the row bands paid alone on both sets and then paid after the ranks. Under the four
forms the start falls below the row bands' sum alone. The first pass then leaves them out of the order, and the
second pass never offers them. hst_acs shows the same gate. Its level of each frame paid after the ranks at each site
under the sites. Alone under the four forms it sums to 57,007,079 bytes against a start of 56,552,615. The next entry
tests the sieve without the gate.

The cost. Each price codes every form of the set, and the byte form is the slowest of them.

| sets | ms, sites | ms, four forms | peak kB, sites | peak kB, four forms |
|---|---|---|---|---|
| 40 camera raws | 1,748,380 | 4,448,500 | 465,984 (QooCam) | 853,600 (QooCam) |
| 31 earlier sets | 3,473,480 | 9,292,040 | 1,922,864 (ccd_flat) | 2,238,768 (ccd_flat) |

The peak grows most where the byte form's blocks run side by side. adv_swapped goes from 454,432 kB to 881,968 kB,
and keck_lris from 245,648 kB to 522,656 kB. A goal of -P could limit the sieve's prices to one form. No run here
tested that.

Status: measured. The reports lie in ~/compress_bench/sensors/run_merged and ~/compress_bench/noise_catalog/run_merged31.
merged_compare.py in ~/compress_bench/sensors/tools gives each table.

## The efficacy of each formula in Lean (host)

Each formula of the catalog now holds an efficacy in Lean beside its restore (NoiseCatalog/Efficacy.lean). An
efficacy names a measure and the fields where the formula applies. It proves that the strip never raises the measure
there. It also gives a witness where the measure falls. NoiseCatalog/Hypotheses.lean names the witnesses of all eleven
formulas in one theorem, `efficacy_witnessed`.

| formula | measure | hypothesis | witness |
|---|---|---|---|
| the common step | the total of the rest | none | 100, 104, 108, 112: 424 to 6 |
| the step with its remainders | the total of the rest | none | the mosaic 0, 4, 3, 7: 14 to 1 |
| the ranks of the values | the total of the rest | none | 5, 9, 5: 19 to 1 |
| the ranks at each site | the total of the rest | none | one value at each site: 27 to 0 |
| the mean image | the total of the rest | `NoWrap` | two frames: 64 to 4 |
| the row bands | the total of the rest | `NoWrap` | bands: 28 to 4 |
| the column bands | the total of the rest | `NoWrap` | bands: 28 to 12 |
| the level of each frame | the total of the rest | `NoWrap` | two frames: 64 to 20 |
| the clips at 65,535 | the span of the rest | none | 0, 7, 9: 9 to 2 |
| the clips at 255 | the span of the rest | none | 255, 7, 9: 248 to 2 |
| the impulses | the span of the rest | none | the spike: 80 to 0 |

`NoWrap` asks that each value of the term less the least rest lie at or above 0. A term formula then takes from each
sample a value no larger than the sample (`term_lowers`). The total cannot measure the points. A clip at 0 takes its
neighbor's value, and the total rises. The span, the greatest sample less the least, never widens for any marks
(`points_lowers`). Each prediction is a sample of the field, a neighbor in its own row (`prediction_mem`).

A measure of the rest bounds no crystal's bytes. kcr's price lies outside the model, and the sieve's counts settle
what pays. The efficacy proves the direction of each strip, and the witness proves a fall in that direction.

Status: proved. lake build is clean, with no sorry. Each theorem rests on propext, Quot.sound and Classical.choice.

## The gate of the sieve's first pass, and -P's goal under -N (host and device)

The first pass of `arto -N` put a reader into the order only where it paid alone. The second pass never offered the
rest. Under the four forms, FIMI X8SE and Leica M8 lost their row bands to that gate (the entry before). The row bands
cost alone there, yet they paid after the ranks at each site.

Three builds ran. The first drops the gate: each reader with a term joins the order, and the payers still come first.
The second adds a skip to the second pass. The third ties the gate to -P's goal.

The gate dropped, with no skip. On the Pi, 18 camera raws ran before the run stopped for the skip. FIMI got its 4,374
bytes back, and 17 sets ended the same. The 18 took 2,879,610 ms against 2,130,070. The device session ran depth and
SAR on its host arto, a 5960X:

| source | ms, gate | ms, no gate | end bytes, both | terms kept |
|---|---|---|---|---|
| tum_depth_64 | 105,606 | 213,457 | 4,904,246 | 0 |
| sar_16001 | 1,015,229 | 1,933,239 | 124,141,807 | 0 |

The peaks match within 20,480 bytes on both. The EM movie fails in both builds at -M 24 GiB. A cell of 3,585,189,974
bytes does not fit the temporary tier. -N refuses the TESS cube, since its element takes 32 bits.

The skip. While the sieve keeps no term, each strip before went back, and the field is the source. A second price of
a reader then repeats its first price. A reader whose sum alone lies at or above the start thus cannot pay. The second
pass now passes over it with no read, and the noise sieve still counts the offer. `sieve_skip` in NoiseCatalog/Arto.lean proves that the sieve with the skip ends where the sieve
without it ends, for every price.

The device session ran depth and SAR again on its host arto, with the gate and with the skip in turn:

| source | ms, gate | ms, skip | end bytes, both | terms kept | peak set, gate | peak set, skip |
|---|---|---|---|---|---|---|
| tum_depth_64 | 109,766 | 107,520 | 4,904,246 | 0 | 295,972,864 | 296,677,376 |
| sar_16001 | 938,420 | 908,042 | 124,141,807 | 0 | 4,740,132,864 | 4,740,194,304 |

The commit peaks match within 65,536 bytes. Each restore gives every sample back. With the skip, the sieve with no gate
takes the time of the gate on both sources.

The gate dropped, with the skip, on all 71 sets. Each run exits 0, and each restore gives every sample back.

| set | end, gate | end, no gate | change | the term the gate lost |
|---|---|---|---|---|
| Leica M8 | 5,098,979 | 5,075,233 | -23,746 | the row bands, after the ranks at each site |
| FIMI X8SE | 5,551,695 | 5,547,321 | -4,374 | the row bands, after the ranks at each site |
| OnePlus One | 8,632,987 | 8,632,817 | -170 | the column bands, after the ranks at each site |
| adv_ramp | 981 | 824 | -157 | the row and column bands, after the ranks of the values |
| adv_tile | 220,370 | 220,227 | -143 | the column bands, after the ranks at each site |
| hst_acs | 48,503,529 | 48,503,411 | -118 | the clipped samples, after the ranks at each site |

| sets | end, gate | end, no gate | ms, gate | ms, no gate |
|---|---|---|---|---|
| 40 camera raws | 384,853,376 | 384,825,086 | 4,448,500 | 5,775,300 |
| 31 earlier sets | 688,461,150 | 688,460,732 | 9,292,040 | 12,372,450 |

No set grows. The 71 sets end 28,708 bytes lower for 4,407,210 ms more. The peaks stay the same. The skip fires on
10 sets alone. Most sets keep the ranks at each site or the ranks of the values. Each reader that cost alone then takes
its full second price.

The goal. -P's goal now picks the gate (the user's choice). Under `size`, the default, the first pass orders each
reader with a term. Under `encode` and `decode` the gate stays. -N refuses a form in -P with exit 2, since the sieve
prices every form. On FIMI X8SE:

| -P | end bytes | terms kept | restore |
|---|---|---|---|
| none | 5,547,321 | 2 | 8,294,400 of 8,294,400 |
| size | 5,547,321 | 2 | 8,294,400 of 8,294,400 |
| encode | 5,551,695 | 1 | 8,294,400 of 8,294,400 |
| decode | 5,551,695 | 1 | 8,294,400 of 8,294,400 |

The Lean model takes the goal as `gate`. `admitted_reads` gives that each reader of the order reads a term. Under the
encode and the decode, `gated_pays` gives that each reader of the order pays alone. Under the size, `size_admits_all`
gives that the order holds each reader with a term. `order_payers_first` gives that the payers come first. Each theorem
rests on propext and Quot.sound at most.

Range.lean on the Pi. The device session made the range coder's proof compile (main 36b5fb50b). The whole noise
catalog now builds on the Pi in 6.41 s, with a peak of 607,488 kB under a cap of 1,500 MB. The two earlier crashes of
the Pi came from the file before that fix. `decode_encode` rests on propext, Classical.choice and Quot.sound.

Status: measured; the goal ships. The reports lie in
~/compress_bench/sensors/run_gate, run_gate_noskip and goal_check, and in ~/compress_bench/noise_catalog/run_gate31.

## The priced parse of kcr's byte form (host)

The byte form of kcr now prices its parse, as the normal mode of LZMA does. A binary tree finds the matches at each
place, to a depth of 48 nodes. The parse prices each token in its model, in sixteenths of a bit. It keeps the cheapest
path over a part of 4,096 places. A match of 256 bytes or more ends the part, and the parse takes it whole. Four
distances repeat, and a repeat costs fewer bits than a new distance.

A match reaches 64 KiB back, and its length runs to 65,535 bytes. The format changes with the decoder. Each work holds a
tree of twice the reach, 1 MiB of links. The eight works of the byte form thus stay within -M 50327272. At a reach of
2 MiB each work holds a tree of 16 MiB, and the six files fail at that budget.

kcr_bytes_check codes a file in the blocks of 2 MiB of the byte form, on one thread. It decodes each block and compares
it with the source. On the depth piece, two runs of each coder on the 5960X:

| coder | bytes | encode | decode |
|---|---|---|---|
| the lazy parse, reach 32 KiB | 4,904,032 | 11,505 ms, 13,601 ms | 687 ms, 791 ms |
| the priced parse, reach 64 KiB | 4,102,775 | 29,567 ms, 25,876 ms | 781 ms, 686 ms |

The priced parse codes 801,257 bytes less, and its encode takes about twice the time. The decode keeps its time.

The depth piece through the priced parse, with one setting changed in each row. `KCR_BYTES_NICE` is the length that
ends a part, and `KCR_BYTES_DEPTH` the depth of a find:

| reach | `KCR_BYTES_NICE` | `KCR_BYTES_DEPTH` | repeats | bytes |
|---|---|---|---|---|
| 2 MiB | 256 | 48 | 4 | 4,036,453 |
| 2 MiB | 64 | 48 | 4 | 4,081,047 |
| 2 MiB | 64 | 48 | 1 | 4,157,401 |
| 512 KiB | 256 | 48 | 4 | 4,089,350 |
| 256 KiB | 256 | 48 | 4 | 4,098,055 |
| 128 KiB | 256 | 48 | 4 | 4,100,764 |
| 64 KiB | 256 | 48 | 4 | 4,102,775 |
| 64 KiB | 128 | 48 | 4 | 4,110,864 |
| 64 KiB | 64 | 48 | 4 | 4,124,072 |
| 64 KiB | 256 | 24 | 4 | 4,117,781 |
| 64 KiB | 256 | 16 | 4 | 4,147,582 |

The reach past 64 KiB buys 66,322 bytes at most, and the budget holds 64 KiB. The repeats buy 76,354 bytes.

On the edge inputs each block comes back byte for byte. The inputs are one, two, three and four bytes, zeros, random
bytes, pairs, words and a mix. A text of 1,724,829 bytes of words codes to 110,930 bytes against 118,881. Its encode
takes 1.27 s against 0.37 s. 1 MiB of random bytes codes to 1,074,810 bytes against 1,075,187. engine_codec_test
passes its 7 checks. Host arto over the six files gives the bytes and the roots of device arto below.

Status: measured; the priced parse ships at a reach of 64 KiB.

## The priced parse of kcr's byte form (device)

Device arto with the priced parse, -M 50327272. `arto -d` gives each file back byte for byte, and `-t` passes on each:

| file | bytes, lazy parse | bytes, priced parse | change | root |
|---|---|---|---|---|
| SDSS cube | 3,879,266 | 3,877,764 | -1,502 | 9ec7a7fb044238fe |
| Keck LRIS | 4,764,993 | 4,764,788 | -205 | 268a435a6214c32d |
| HST ACS | 16,005,738 | 14,735,680 | -1,270,058 | eb06825a0bbdec01 |
| JWST NIRCam | 44,026,069 | 44,024,925 | -1,144 | f89345f63df8674a |
| Sentinel-2 B05 | 24,051,961 | 24,051,742 | -219 | 9ac18d485eb54fc1 |
| Sentinel-2 B8A | 23,968,787 | 23,968,599 | -188 | 4db01517d1920f59 |

No crystal shrinks under xz at `-9e -T1` or under zstd at `-19 --long=27`:

| crystal | kcr | xz | zstd |
|---|---|---|---|
| SDSS cube | 3,877,764 | 3,878,020 | 3,877,867 |
| Keck LRIS | 4,764,788 | 4,765,088 | 4,764,912 |
| HST ACS | 14,735,680 | 14,736,476 | 14,736,032 |
| JWST NIRCam | 44,024,925 | 44,027,168 | 44,025,946 |
| Sentinel-2 B05 | 24,051,742 | 24,052,996 | 24,052,307 |
| Sentinel-2 B8A | 23,968,599 | 23,969,848 | 23,969,161 |

The depth piece, -M 268435456, with `-p`. The TIFF runs with `-a tyx`:

| source | -P | bytes | kept | encode | -t | -d |
|---|---|---|---|---|---|---|
| depth piece, .stack | size | 4,102,998 | bytes | 17,156 ms | 495 ms | no bridge |
| depth piece, .stack | decode | 13,105,792 | words | 5,758 ms | 3,064 ms | no bridge |
| depth piece, TIFF | size | 4,103,579 | bytes | 19,369 ms | 489 ms | 750 ms |
| depth piece, TIFF | decode | 13,106,373 | words | 6,542 ms | 3,073 ms | 3,233 ms |

The TIFF comes back byte for byte under both goals. Under `-P size` the depth piece ends 801,256 bytes lower, and the
bytes phase takes 4,299 ms. xz still codes the depth piece to 3,700,452 bytes, 402,546 under arto.

The zarr check on the organoid zarr, -M 50327272: the shard takes 79,156,801 bytes against 79,729,862, root
1e5e4a471f68cb62. The encode takes 275,361 ms against 171,945. `-t` takes 27,867 ms against 33,802, and `-d` 27,444 ms
against 34,855. The store comes back byte for byte.

Status: measured. The priced parse costs the zarr 103 s of encode for 573,061 bytes.

## The cells of the sieve on a large source (host)

`arto -N` does not sieve the EM movie at -M 24 GiB. The pool refuses a cell of 3,585,189,974 bytes on the temporary
tier, while the program holds 22,514,602,208 bytes. A build of host arto in build/cell_trace writes a line for each cell of 1 MiB or
more. The line holds the bytes, the tier, the bytes that the program then holds, and the calls that asked. The tree's
pool stays as it is.

The cells of one run, with N samples. The depth piece holds 19,660,800 samples, and the SAR scene 256,032,001. The EM
movie holds 1,791,313,920, and its column comes from the formulas of the code:

| cell | taken by | tier | life | depth piece | SAR scene | EM movie |
|---|---|---|---|---|---|---|
| the lanes of the source | engine_source_read | temporary | the run | 39,321,601 | 512,064,002 | 3,582,627,840 |
| the copy of the lanes | arto_sieve_cells | temporary | the run | 39,321,600 | 512,064,002 | 3,582,627,840 |
| `coded` | arto_sieve_cells | temporary | the run | 9,839,280 | 512,064,002 | 895,741,616 |
| the remainders | arto_sieve_cells | temporary | the run | 39,321,600 | 512,064,002 | 3,582,627,840 |
| the points of the clips | arto_sieve_cells | temporary | the run | 19,660,816 | 256,032,016 | 1,791,313,936 |
| the points of the impulses | arto_sieve_cells | temporary | the run | 19,660,816 | 256,032,016 | 1,791,313,936 |
| the sums of a page | noise_page_read | temporary | one read | 2,457,600 | 2,048,256,008 | 188,559,360 |
| the coefficients | entry_lattice_encoded | temporary | one price | 78,643,200 | 1,024,128,004 | 7,165,255,680 |
| the work of the encode | compression_work_taken | temporary | one price | 8,940,656 | 87,208,340 | |
| the room of the encode | compression_context_encode | temporary | one price | 39,613,116 | 515,127,068 | 3,585,189,974 |
| the stream of the words | compression_context_room | persistent | one price | 13,105,632 | 182,232,252 | |
| the values of the flat form | entry_flat_coded | temporary | one price | 78,643,200 | 1,024,128,004 | 7,165,255,680 |
| the room of the flat form | compression_context_encode | temporary | one price | 39,366,756 | 513,098,704 | |
| the stream of the flat form | compression_context_room | persistent | one price | 18,561,136 | 124,141,652 | |
| the bound of the byte form | entry_iapx_formed | temporary | one price | 44,238,196 | 576,090,122 | |
| the works of the byte form | compression_blocks_taken | temporary | one price | 15,308,544 | 15,315,776 | |
| the most that the run holds | | | | 333,273,592 | 5,121,376,552 | |

Each cell under 1 MiB is out of the table: the ranks, the tables of the sites, and the terms of the depths and the
scalars. The two cells of points each hold room for one sample in 16. The SAR scene holds one frame, and so its page is
the whole scene. There `coded` takes the count of a page, and a page read takes 8 bytes for each sample.

The sieve's own cells hold 8.57 bytes for each sample of the depth piece, for the whole run. Each price of a term or a
rest codes the whole field into a crystal, and the run then keeps its length alone. On the depth piece the run holds the
most in the flat form of a price, while it still holds the stream of the words. That is 16.95 bytes for each sample.
On the SAR scene the run holds the most in the read of the mean image, at 20.0 bytes for each sample.

On the EM movie the sieve's own cells take 15,226,253,008 bytes. The coefficients of the first price of the rest add
7,165,255,680. The terms, the ranks and the tables of the sites add 49,292,856. The encode's work and the tower's
scratch hold the last 73,800,664 of the 22,514,602,208. The room of the encode then does not fit.

Status: measured. The fix is the entry below.

## The sieve counts its prices (host and device)

The user chose the fix: the price of the whole field, by count alone, and the copy of the lanes kept for the end check.

A price now counts the bytes of each form and writes no code. The range coder over no bytes counts the bytes that it
would write. It also keeps the run of 0 bytes at the end of its code, and the finish leaves that run out. That run
equals the run that the finish took off the written bytes. A count thus writes into no cell, and no cell of the
byte form holds its code. Its floors code on the host, since the device's job writes into the room.

The readers of points count their points first. Each then takes a cell at the count, and the squares of the price take
a cell of their own. The restore of the term gives the cell of the points back. `coded` then holds a page or a depth
at most. The room of one sample in 16 stays the bound of a reader of points.

The sieve's report on the depth piece and on the HST ACS raw equals the report of the build before, line for line. On
HST the impulses offer 304,465 points alone, and 303,966 after the kept term. Host arto, the build of the reports:

| source | peak, before | peak, after | ms, before | ms, after |
|---|---|---|---|---|
| tum_depth_64 | 333,273,592 | 208,101,344 | 209,056 | 197,255 |
| j6la01umq_raw | 207,775,864 | 172,128,600 | 91,473 | 88,618 |

The EM movie at -M 24 GiB with `-a tyx` passes its first price, the crystal of the whole movie at 275,384,423 bytes,
in 779 s. The run then holds 18,083,375,088 bytes at most, 10.1 bytes for each sample. The build before stops at that
price, while it holds 22,514,602,208 bytes. The cells at the peak: the lanes, their copy and the remainders,
3,582,627,840 bytes each, `coded` at 47,139,840, the terms, and the coefficients at 7,165,255,680.

Host arto and device arto over the six files give the bytes and the roots of the priced parse (the entry before the
cells). The device's times, -M 50327272:

| file | bytes | encode | test | root |
|---|---|---|---|---|
| SDSS cube | 3,877,764 | 6.24 s | 0.86 s | 9ec7a7fb044238fe |
| Keck LRIS | 4,764,788 | 4.32 s | 0.82 s | 268a435a6214c32d |
| HST ACS | 14,735,680 | 14.64 s | 3.91 s | eb06825a0bbdec01 |
| JWST NIRCam | 44,024,925 | 57.16 s | 4.53 s | f89345f63df8674a |
| Sentinel-2 B05 | 24,051,742 | 28.28 s | 5.73 s | 9ac18d485eb54fc1 |
| Sentinel-2 B8A | 23,968,599 | 29.60 s | 4.82 s | 4db01517d1920f59 |

The range check, kcr_range_check, passes its 10 checks. Two of them count each walk and the 64 likely decisions over
no bytes, and each count equals the bytes stored. The byte check, kcr_bytes_check, counts each block of the edge
inputs and of the depth piece over no bytes. Each count equals its code.

The whole sieve of the EM movie, -M 24 GiB with `-a tyx`, exits 0 in 6,345,000 ms. It holds 18,084,454,592 bytes at
most. It ends at 275,384,423 bytes, kcr's own, with 0 terms kept, and the restore gives 1,791,313,920 of 1,791,313,920
samples back. Each reader costs alone:

| reader | in all, alone | against kcr |
|---|---|---|
| the level of each frame | 275,384,575 | +152 |
| the ranks of the values | 275,384,735 | +312 |
| the ranks at each site of the mosaic | 275,384,831 | +408 |
| the impulses | 275,414,536 | +30,113 |
| the column bands | 283,259,100 | +7,874,677 |
| the row bands | 343,084,503 | +67,700,080 |
| the mean image | 409,199,291 | +133,814,868 |

The clipped samples count 1,175,202,982 points against a room of 111,957,121, and so they offer nothing and take no
cell. The common step and the remainders find no term. The skip passes over each reader of the order with no read.

Status: measured. The sieve reaches the EM movie at -M 24 GiB.

## The counts of the EM movie: a zero map and the values (host)

The question is what a reader of sparse counts can earn on the EM movie. The clipped samples of the sieve are an
electron counter's zeros, and the order has no reader for them. Scripts in `build/em_counts` split the movie, and kcr,
arto, and the order stay as they are.

The census, in exact integers, over 76 frames of 4,092 rows and 5,760 columns:

| value | samples |
|---|---|
| 0 | 1,175,202,784 |
| 1 | 496,207,066 |
| 2 | 103,909,502 |
| 3 | 14,380,568 |
| 4 | 1,479,653 |
| 5 | 120,228 |
| 6 | 8,003 |
| 7 | 447 |
| 8 | 22 |
| 9 | 3 |
| 26 to 118 | 4,064 |

The nonzero samples count 616,111,136. Each frame holds from 15,453,323 to 15,477,593 zeros. The longest run of zeros
along x is 47, and along t it is 49. In raster order no run of zeros passes 47, across the ends of rows too.

The forms: the zero map at 1 bit a sample, packed along x. The values are the nonzero samples in raster order, and the
values less 1 are the same values minus 1. The runs are the run of zeros before each nonzero sample, a span rule as
the points take it. Host arto codes each part with kcr, as a raw stack at rows of 5,760. The last row of the values
and of the runs takes 1,504 samples of pad.

| part | kcr (arto) | xz -9e | zstd -19 --long=27 | order-0 bound |
|---|---|---|---|---|
| the zero map | 216,768,614 | 211,034,792 | 209,471,083 | 207,913,922 |
| the runs | 209,150,310 | 227,433,888 | 212,743,579 | 207,909,997 |
| the values | 65,062,974 | 72,117,928 | 73,157,870 | 64,294,337 |
| the values less 1 | 65,026,186 | 72,118,568 | 73,149,259 | 64,294,337 |

The xz and zstd runs read the runs as LEB128, one byte each, with the trailing run of 2 at the end. The
runs take the same bytes with kcr as one u8 plane or as three u16 planes. The two high u16 planes take 255 bytes each.

| form | bytes | against kcr's 275,384,423 |
|---|---|---|
| the runs and the values less 1, kcr | 274,176,496 | -1,207,927 |
| the zero map with zstd and the values less 1 with kcr | 274,497,269 | -887,154 |
| the zero map and the values less 1, kcr | 281,794,800 | +6,410,377 |
| the order-0 bound of the samples | 272,208,259 | -3,176,164 |

The least form is the runs with the values less 1, both with kcr. It takes 274,176,496 bytes against 275,384,423 for
kcr's crystal of the whole movie. The values less 1 save 36,788 bytes over the values with kcr. The general coders are
yardsticks alone, and no form takes one.

The zero map and the runs have one order-0 bound to 3,925 bytes. The zeros thus fall with no clusters, and the runs
lose no bits to the map. The crystal of the whole movie is 3,176,164 bytes over the order-0 bound of the samples.
The split takes back 1,207,927 of them. A form under 272,208,259 bytes needs context across the samples. With kcr,
the runs take 1,240,313 bytes over their order-0 bound, and the values less 1 take 731,849 over theirs.

The idr0054A entry (R6) does not hold on EM. On the 27 u1 channels of idr0054A the least form takes 65,048,333 bytes
against 136,218,101 for arto's crystals. On the EM movie it takes 274,176,496 against 275,384,423.

Status: measured. The split wins by 1,207,927 bytes, and the choice of a form goes to the user.

## The priced byte parse and the counted price over 71 sets (host)

The device session gave kcr's byte form a priced parse (main e2b68625d). On that build, arto -N ran over the 71 sets of
the Pi, one at a time. The baseline is the sieve of 19 December under -P size, with the parse before. Each run exits 0,
and each restore gives every sample back. No set grows.

| sets | start, before | start, priced | end, before | end, priced | end, change | ms, before | ms, priced |
|---|---|---|---|---|---|---|---|
| 40 camera raws | 440,796,376 | 429,082,351 | 384,825,086 | 384,790,170 | -34,916 | 5,775,300 | 6,949,320 |
| 31 earlier sets | 707,948,467 | 698,066,720 | 688,460,732 | 686,772,993 | -1,687,739 | 12,372,450 | 14,643,560 |

| set | end, before | end, priced | change | ms, before | ms, priced |
|---|---|---|---|---|---|
| hst_acs | 48,503,411 | 47,694,467 | -808,944 | 981,220 | 718,160 |
| adv_palette | 1,376,090 | 1,068,890 | -307,200 | 41,510 | 49,710 |
| ccd_dark | 111,969,648 | 111,721,747 | -247,901 | 2,146,300 | 2,899,350 |
| ccd_light | 25,739,924 | 25,511,233 | -228,691 | 487,870 | 605,490 |
| adv_labels | 114,801 | 68,741 | -46,060 | 51,270 | 38,420 |
| adv_tile | 220,227 | 177,851 | -42,376 | 68,470 | 68,540 |
| HUAWEI VOG-L29 | 5,037,384 | 5,002,468 | -34,916 | 99,470 | 125,730 |
| OBXXXX1A_2frame | 53,396 | 46,829 | -6,567 | 11,690 | 6,200 |

The 71 sets end 1,722,655 bytes lower for 3,445,130 ms more. On the camera raws the start falls by 11,714,025 bytes,
and the end by 34,916 alone. The ranks at each site already take what the byte form now takes, as under the four
forms. On hst_acs the sieve runs faster, since its least form changes.

The counted price. The device session then priced each crystal of the sieve by its count alone (main 545a533f0). A
price no longer writes its code. Four sets ran again on main 3a80204a0, which holds that change:

| set | report | ms, written | ms, counted | peak kB, written | peak kB, counted |
|---|---|---|---|---|---|
| adv_palette | the same line for line | 49,710 | 49,830 | 85,792 | 65,296 |
| OBXXXX1A_2frame | the same line for line | 6,200 | 6,200 | 24,672 | 21,616 |
| hst_acs | the same line for line | 718,160 | 712,700 | 941,088 | 642,592 |
| HUAWEI VOG-L29 | the same line for line | 125,730 | 126,240 | 158,736 | 139,792 |

Status: measured. The reports lie in ~/compress_bench/sensors/run_kcrparse and memfix_check, and in
~/compress_bench/noise_catalog/run_kcrparse31.

## The EM movie in groups of pages (host)

A TIFF stack whose pages each take one chunk cuts into tiles of whole pages. The EM movie stores each frame of
4,092 by 5,760 as one strip. Its grid thus cuts no tile below a whole frame.

Where not one row of chunks of every page fits the budget, the tiles of the grid take groups of pages. A tile takes
as many whole pages as fit the budget, and one page cut into squares where not one page fits. The record of such a
grid takes a tenth word, the pages of a tile, and its stored word names it. Without -M the budget is the pool,
8,589,934,592 bytes.

Host arto encodes the EM movie with `-a tyx` and no -M. The grid takes 4 tiles: three of 22 frames and one of 10.

| tile | frames | bytes | samples |
|---|---|---|---|
| 0 | 22 | 79,414,735 | 518,538,240 |
| 1 | 22 | 79,457,590 | 518,538,240 |
| 2 | 22 | 79,481,530 | 518,538,240 |
| 3 | 10 | 36,058,255 | 235,699,200 |

| run | crystal | peak working set | seconds |
|---|---|---|---|
| the whole movie, -M 24 GiB | 275,384,423 | 18,084,454,592 | 779 |
| groups of pages, the pool | 274,412,967 | 4,956,274,688 | 1,095 |

The tiles take 971,456 bytes less than the whole movie, and a quarter of its memory. The crystal reads back, and
the parent comes back byte for byte. The seconds of the whole movie are those of its first price under -N.

The six files of device arto give the same bytes and roots at -M 50,327,272. A single page never takes groups of
pages, and the grid of a stack whose row of chunks fits stays as it was. The check of the shard writer passes 544
checks with 0 failed. Its new cases cut a stack of two pages into one whole page a tile, and into squares of 8.

Status: measured. The EM movie encodes within the pool.

## The sieve over the tiles of an image (host)

arto -N cuts an image over the budget into the grid that the compress cuts. The sieve then runs over each tile as a
field of its own. Only one tile is in memory at a time. A tile of one value throughout has no crystal, and the sieve
passes it. The report ends with the sums over the tiles.

Host arto runs -N over the EM movie with `-a tyx` and no -M. The grid takes 4 tiles, as the encode cuts it.

| tile | frames | first price | end | terms kept |
|---|---|---|---|---|
| 1 | 22 | 79,414,807 | 79,414,807 | 0 |
| 2 | 22 | 79,457,679 | 79,457,679 | 0 |
| 3 | 22 | 79,481,619 | 79,481,619 | 0 |
| 4 | 10 | 36,058,343 | 36,058,343 | 0 |

| run | first price | end | peak working set | seconds |
|---|---|---|---|---|
| the whole movie, -M 24 GiB | 275,384,423 | 275,384,423 | 18,084,454,592 | 6,345 |
| the tiles, the pool | 274,412,448 | 274,412,448 | 4,747,862,016 | 5,677 |

The restore gives 1,791,313,920 of 1,791,313,920 samples back. No tile keeps a term, as the whole movie keeps none.

B05 at -M 50,327,272 cuts into 36 tiles, and 2 of them hold one value throughout. The sieve over the other 34 ends
at 24,045,720 bytes against 24,051,028, with 3 terms kept. The restore gives 28,042,948 of 28,042,948 samples back.
The run takes 343 s at a peak working set of 67,248,128 bytes.

Status: measured. The sieve over the EM movie runs within the pool.

## The rank form of a wide element in Lean (host)

A crystal of a 32-bit or a 64-bit element can hold each sample as its rank beside a table of the distinct values.
The file deps/arto/theory/noise_catalog/NoiseCatalog/RankForm.lean now models that form as entry_listing.c writes and reads it. The width
is a variable, and each theorem holds at both widths.

| part of the C | theorem | what it proves |
|---|---|---|
| entry_rank_lanes_key | `split_joined` | the lanes come back from the word |
| entry_rank_key, entry_rank_word | `wordOf_keyOf`, `keyOf_wordOf` | the turn of a float is a bijection |
| entry_rank_key | `key_negative`, `key_positive`, `key_signs` | the keys order as the floats do, by sign and size |
| entry_rank_sorted | `sorted_ascending`, `mem_sorted` | a pass for each digit sorts the keys and loses none |
| entry_rank_of | `search_finds` | the search ends at the one index that holds the key |
| entry_rank_side | `side_holds`, `side_least`, `side_most` | the side is the least that holds the table, and 256 at most |
| entry_rank_keys | `readTable_tableWords` | the read takes each table that the writer writes |
| entry_rank_keys | `readTable_only` | the words that the read takes are the words that the writer writes |
| entry_ranks_encode, entry_ranks_decode | `ranks_lane`, `decode_encode` | each rank fits its lane, and each lane of each sample comes back |

`readTable_only` says more than the round trip. A table has one form alone, and the read refuses every other form of
the same values.

The check utils/test/includes/compute/entry/rank_form_check holds the model to the C. It takes entry_listing.c whole and calls
its static functions. 16 checks ran, and 0 failed. They cover 65,536 pairs of words at each width, and the side of
each count from 1 to 65,536. They also sort 1,024 keys at each width against an insertion sort, and read back the
table of each. The read refuses a step of 0, a step past the width, and a word past the table.

The model leaves three things to the C check or to other proofs. It states the turn of a float as sums, and the C uses
bits. It states a pass as the keys of each digit in turn, and the C counts them. The code of the ranks and the table by
kcr lies outside it, as does the limb where the table starts.

Status: proved and checked. The whole catalog builds under a cap of 1,500 MB, with no sorry. Each theorem rests on
propext, Quot.sound and Classical.choice at most.

## The head of a crystal in Lean (host)

A crystal opens with 15 words. A mask names the words that differ from a base, and each number takes 7 bits a byte.
The file deps/arto/theory/noise_catalog/NoiseCatalog/Head.lean now models that head as krep_io.c writes, reads and checks it.

| part of the C | theorem | what it proves |
|---|---|---|
| krep_length_put, krep_number_read | `read_put` | each word of 64 bits reads back, whatever follows it |
| krep_length_bytes | `put_length` | the count is the count of the bytes that the writer writes |
| krep_head_put, krep_head_parsed | `parsed_put` | the head reads back against any base, whatever follows it |
| KREP_CRYSTAL_HEAD_BYTES_MAX | `head_most` | a head takes 160 bytes at most |
| krep_lanes | `lanes_spec` | the product of the extent where it lies from 1 to 2^40, and 0 elsewhere |
| krep_crystal_head_from | `ceil_no_wrap` | the counts of chunks and limbs wrap in no head that the checks take |
| krep_crystal_head_from | `table_starts` | the table of the ranks starts past their last bit and inside the stream |
| krep_crystal_head_from | `basis_word` | the checks leave the basis word no bit without a name |

The model also found where the reader takes more than the writer writes. Each case has a witness in Lean and a row in
the C check.

| case | theorem | witness |
|---|---|---|
| a byte of 0 after a number | `padded_reads` | 133, 0 reads as 5 |
| a tenth byte past bit 63 | `high_bits_drop` | the reader drops the bits above bit 63 |
| a mask that names a word equal to its base's | `idle_word_reads` | 17, 1, 172, 2 reads as 16, 172, 2 does |

One head thus has many byte forms. Each form gives the same words, and no lane reads wrong. The table of the ranks
differs here, as its read refuses every form but the writer's. A reader that refuses these forms stays a proposal,
because it changes the head.

The check utils/test/includes/file_defs/krep/krep_head_check holds the model to the C. It takes krep_io.c whole and
calls its static functions. 17 checks ran, and 0 failed. They cover 65,536 numbers of 0 to 64 bits, and 65,536 heads
against bases that share words.

The model leaves out the checks of the parent's words, the seal, and the 16 bytes that open a k-file.

Status: proved and checked. No theorem uses sorry.

## A number has one byte form alone, and the mask's rule broke a shard (host)

The entry before this one found three byte forms that the reader took and the writer never wrote. The user chose to
refuse them. The reader now refuses two of the three. The third fails as a change to the reader alone.

| case | theorem | the read now |
|---|---|---|
| a byte of 0 after a number | `padded_refused` | refuses 133, 0 |
| a tenth byte past bit 63 | `high_bits_refused` | refuses a tenth byte of 2 |
| a mask that names a word equal to its base's | `idle_word_reads` | takes it as before |

**The failure.** A first build refused all three. Its Lean checked, and its C check gave 0 failed of 18. The zarr
store idr_6001240 then did not restore from its shard, and the arto of before restored it.

A shard's first crystal
goes against a base of all 0. The loads in entry_crystal.c, the list in arto.c and the device's batch read it against
its own head. Its mask then names words equal to that base's. The model and the check covered the base that the
format names, and no load used that base there.

The mask's rule went back. Its refusal needs each of those callers to give the first crystal a base of all 0. That
stays a proposal.

Three theorems of Head.lean now cover the case.

- `read_only`: the bytes of a number that the reader takes are the bytes that the writer writes.
- `parsed_form`: the mask and the words fix each byte of a head that reads.
- `own_base`: a head that went against any base reads back against its own words. The loads are thus right.

The construction set's head, the lengths and the shard's tags read through the same call. They take the same rule,
and krep_length_put writes each of them. The writer did not change.

The check krep_head_check has two rows more, and 19 checks ran with 0 failed. One reads 65,536 heads against their own
words. The other changes one byte in each of 65,536 heads. The mask and the words of each head that still reads put
the same bytes again.

The arto of before wrote five real sources, and the new arto read each file.

| source | bytes of the crystal or shard | the new read of the older file |
|---|---:|---|
| a FITS of Keck LRIS, a shard | 4,759,177 | restored whole |
| a FITS of gzip tiles | 84,139 | restored whole |
| the zarr store idr_6001240, a shard of 6 crystals | 28,294,083 | restored whole |
| an npy | 53,451 | verified with -t, as an npy has no bridge |
| a stack of the SDSS | 3,865,442 | verified with -t, as a stack has no bridge |

Status: the numbers adopted, the mask refuted for the reader alone.

## A head has one byte form alone against its base (host)

The entry before this one left the mask's rule as a proposal. The user chose to take it. Each reader of a shard now
gives the first crystal a base of all 0, as kcr.h names. The read of a head then takes the writer's mask alone.

| place | before | now |
|---|---|---|
| the two loads of a crystal in entry_crystal.c | the first crystal's own head | all 0, then the first crystal's words |
| the read back of the device's batch | the base after the first crystal moved it | the base that the crystal went against |
| the list of a shard in arto.c | the first crystal's own head | all 0, then the first crystal's words |

One call, entry_base_taken, moves the base for the ingest and the loads alike. A load thus reads the first head once.
No load calls krep_shard_base now. It stays for a reader of one crystal past the first.

Head.lean proves it.

- `parsed_only`: the bytes of a head that the reader takes are the bytes that the writer writes.
- `own_base_refused`: a shard's first crystal reads against a base of all 0, and against its own head it does not.

`parsed_only` takes the place of `parsed_form`, and `own_base` no longer holds. The check krep_head_check ran 19
checks, and 0 failed.

The arto of before and the new arto each wrote these sources, and the new one restored the older file.

| source | crystals | the two files | the restore |
|---|---:|---|---|
| the zarr store idr_6001240 | 6 | same | whole |
| a FITS of Keck LRIS, whole images | 6 | same | whole |
| the same FITS in tiles, -M 16000000 | 20 | same | whole |
| a FITS of gzip tiles, a crystal file | 1 | same | whole |

The npy and the stack of the entry before verify with -t.

Status: adopted on the host. No device ran it. The batch's read back and the batched loads need a run there.

## The byte form of kcr in Lean (host)

kcr codes a run of bytes as tokens: a literal, a repeat of one of four distances, or a new distance. The file
deps/arto/theory/noise_catalog/NoiseCatalog/Bytes.lean models the decoder of kcr_bytes.c. The decoder asks for one decision at a
time, and the range coder of Range.lean answers. Program.lean holds that join. It also covers many streams that share
one model, as the strips of a floor do. The entry after this one uses it.

| theorem | what it proves |
|---|---|
| `bytes_restore` | each chain of tokens that fits an input comes back from its coded bytes as that input |
| `literals_chain` | each input has such a chain: a literal for each byte |
| `number_follow` | each number from 1 to 131,071 comes back |
| `copy_take` | a match extends the output by the input's bytes, also where it overlaps itself |
| `damaged_stops` | over any bytes, the decode ends with `count` bytes or a refusal |
| `damaged_inside` | over any bytes, each context lies inside its table |
| `copyOr_inside` | a copy that the checks take reads only bytes that the decode wrote |

`bytes_restore` names no search and no price. A change to either can move the size, and it can lose no byte while the
tokens fit. The chances may adapt by any rule that learns from the decisions alone.

The proof leaves four things out.

- The search and the prices: the check below tests that their tokens fit.
- The update rule of a chance: the model takes any.
- The match of the model to the C: the check and a read of the code give it, and no proof does.
- The length of a code against its ideal length.

The check kcr_tokens_check takes kcr_bytes.c whole. It ran 11 checks, and 0 failed.

| what the check ran | count |
|---|---:|
| numbers, each back | 131,071 |
| priced parses of 200,000 bytes, each token tested for its fit | 6 |
| priced parses of 1 to 600 bytes, tested alike | 600 |
| parses drawn at random, each back | 606 |
| matches in those parses | 101,317 |
| damaged codes, each stopped inside its count | 6,000 |
| damaged codes that the decode refused | 3,801 |

The check also ran under two sanitizers of clang. The undefined sanitizer gave no report. The address sanitizer gave
one, and no function of the coder is in its stack. It names the string length of MMgr, which reads a whole aligned lane
of a label that the check prints. The coder's work is one region to that sanitizer. It thus sees no step from one part
of the work into the next.

A decode that takes a damaged code gives the right count of bytes, and those bytes can be wrong. The seal finds that,
where a file has one. The byte form alone does not.

Status: proved in Lean and checked on the host. The coder did not change.

## The values of a floor and the order of its strips in Lean (host)

A large floor codes in strips of 64 columns. Each strip has a range of its own, and one model learns from all of them.
A strip can thus read a chance that another strip moved. The file deps/arto/theory/noise_catalog/NoiseCatalog/Values.lean proves
that the floor still comes back.

| theorem | what it proves |
|---|---|
| `value_follow` | each value of a magnitude below 2^32 comes back from its decisions |
| `near_reads` | the contexts of a value follow from eight places and the lattice before |
| `floor_rise` | the order of the host runs each value of a floor one time |
| `floor_ordered` | each place that a context reads comes before its reader |
| `floor_restores` | the floor comes back from its strips, for any model that learns in that order |
| `floor_damaged_inside` | over any bytes, each question lies inside the tables of the model |

`floor_restores` names no rate and no mixer. A change to one can move the size, and it can lose no value
while each chance stays in the coder's span.

The proof leaves five things out.

- The parent of a value: the theorem asks that the floors above hold it. The layout of the bands must give that.
- The head of a plane: `walk_restores` covers it in any order that is sound. No proof gives its order yet.
- The workers: the model runs the strips of a round one after another.
- The model's own steps: the proof takes any, and so it does not say that the host and the device step alike.
- The device: it codes the columns of a round in step, which is another order.

The check kcr_values_check takes compression_context.c whole and runs its workers. It marks each value as the coder
codes it. Each context then tests the marks of the places that it reads. It ran 18 checks, and 0 failed.

| lattice, t z y x | planes | values | damaged streams |
|---|---:|---|---:|
| 1 1 601 715 | 1 | small | 12 |
| 1 1 601 715, with a lattice before | 1 | small | 0 |
| 1 1 3500 129 | 1 | most are 0 | 12 |
| 5 1 291 333 | 1 | small | 12 |
| 5 1 291 333 | 1 | to 2^29 | 0 |
| 2 5 211 257 | 2 | small | 12 |

The first form of the check failed 2 of the 18. The wide values pass the first room of the encode, and the encode then
codes the lattice again. The check counted those values as a fault. It now takes whole passes alone.

A control started every strip of a band in one round. All 16 checks of the order then failed, and the 2 checks of one
value passed. The check can thus see a wrong order. Under the address and the undefined sanitizer of clang, no report
names the coder.

Status: proved in Lean and checked on the host. The coder did not change.

## The bands of a plane, and the plane whole in Lean (host)

The entry before this one left two parts open: the parent of a value, and the order of the head. The file
deps/arto/theory/noise_catalog/NoiseCatalog/Layout.lean closes both. It models the bands as tower_subband and kcr_context.c cut
them.

| theorem | what it proves |
|---|---|
| `bands_cover` | each value of a plane lies in a band |
| `bands_apart` | no value lies in two bands |
| `parent_coded` | the parent of a value lies in a band of the floor above |
| `raster_ordered` | the raster order of the head codes each neighbor first |
| `plane_ordered` | each place that a context reads comes before its reader, over the whole plane |
| `plane_restores` | a plane of any extents comes back whole from its coded streams |
| `plane_damaged_inside` | over any bytes, each question lies inside the tables of the model |

`plane_restores` holds for any count of floors and any cut between the head and the strips. The cut can thus move for
size or speed, and no value is at risk.

The proof still leaves these out.

- The workers and the device: each runs a round in another order than the model.
- The model's own steps: the proof takes any that both sides run alike.
- The words of the C: the model takes numbers with no top.

The check kcr_layout_check writes the Lean's bands again in C, and compares them with kcr_context_bands. It also marks
the band of each value, and tests each parent against the marks. It ran 3 checks, and 0 failed.

| planes | count |
|---|---:|
| each plane of 1 to 9 values an axis, over 0 to 4 floors | 32,805 |
| planes drawn to 70,000 values | 600 |

A control gave each subband a parent, also where the floor above does not split its axes. Its 2 checks of many planes
failed, and the check of one small plane passed. The address and the undefined sanitizer name no function of the coder.

Status: proved in Lean and checked on the host. The coder did not change.

## The range decoder over any bytes in Lean (host)

The file deps/arto/theory/noise_catalog/NoiseCatalog/Damage.lean takes the range decoder over bytes that no encoder wrote. It
takes damaged, short and random ones.

| theorem | what it proves |
|---|---|
| `bitD_steady` | the range stays at 2^24 or more, and each word stays inside 32 bits |
| `norm_ends` | two turns end each normalization |
| `bitD_place` | a decision takes two bytes at most |
| `drive_takes` | a stream takes four bytes, and two at most for each question to it |
| `drive_before` | the bytes past the last place that a decode takes change no answer |
| `opens_below` | the code opens below the range, but for four bytes of 255 |
| `encode_below` | no encoder writes four bytes of 255 first |

`drive_before` bounds the harm of damage. A decode that stops before the damaged bytes gives its whole answer. The
strips of a floor share a model. Thus damage in one strip can reach the values of every strip after that round.

I first took the code to lie below the range at all times. The proof refuted that: four bytes of 255 at the start put
the code at the range. A later shift can then drop the high bits of the code. The decode still ends, and it still reads
inside its bytes. Its values are wrong, as they are for any damage.

The check kcr_damage_check writes the Lean's decoder again in C, over numbers of 64 bits. It compares the code, the
range and the place after each decision. It ran 8 checks, and 0 failed.

| what the check saw | count |
|---|---:|
| streams of random bytes, of runs, and of short lengths | 4,000 |
| streams that a decode read past their end | 854 |
| decisions with the code at the range or past it | 10,017 |
| shifts that dropped a bit of the code | 1,012 |
| encodes tested for four bytes of 255 | 20,000 |

A control let the decoder read one byte past its end, and 4 of its 8 checks failed. In its first run only 3 failed.
My check then changed the bytes past the last place alone, and not those past the end of a short stream. It now changes
both. The address and the undefined sanitizer name no
function of the coder.

The proof still leaves these out: the containers, and a bound of the length that kcr gives.

Status: proved in Lean and checked on the host. The coder did not change.

## The workers of the coder in Lean, on the model of embedded_types (host)

The entries before this one take the strips of a round one after another. On the host, workers run them side by side.
The file deps/arto/theory/noise_catalog/NoiseCatalog/Workers.lean proves that this changes no value and no byte.

It stands on the Lean of embedded_types. `EmbeddedTypes.Integrated` gives the ring its steps, and each ticket has one
grant there. `EmbeddedTypes.RC11` decides the memory order. The catalog now requires that package in its lakefile, as
deps/base/theory/crossing does.

| theorem | what it proves |
|---|---|
| `crew_order` | jobs that share no cell give one memory in any interleaving of their steps |
| `go_inv` | the ring runs each job one time, from its pop to its release |
| `done_read` | where the grantor reads a place as done, the job of that ticket ran to its end |
| `phases_alike` | runs of jobs, with the grantor's code between them, end as one thread ends them |
| `row_reads` | no job of a round reads a value that another job of the round codes |
| `row_own` | the jobs of a round share no cell |
| `floor_alike` | a floor has one code, for any count of workers and of merge parts |
| `hand_forbidden` | a worker that reads a push also reads the data before that push |
| `chain_forbidden` | a job reads each write of the run before it, through the grantor |

A round of one job shares nothing. A large floor gives a job to each strip, and these jobs meet in two places. They
all read the shared model, which no job writes before the merge. The last column of a row also reads the first column
of the strip to its right. The grantor codes that column before the run.

All else belongs to the strip: its range, its bytes, its model and its list of decisions. The C keeps them by strip and
not by thread. A strip can change its worker at each round, and its state must go with it.

`hand_relaxed_allowed` is the control of the memory order. With a relaxed swap or a relaxed read, RC11 allows the new
stamp with the old data.

The check kcr_workers_check codes three lattices with 1, 2, 3, 4, 8 and 16 workers, and with pauses at random places.
Each count wrote the same bytes, and each decoded the code of 1 worker. It ran 10 checks, and 0 failed. These are the
counts of one run.

| what the check saw | count |
|---|---:|
| reads of a context that it tested | 118,379,730 |
| rows that a strip coded on another thread than its row before | 175,516 |
| threads that coded values in one encode, at most | 16 |

Two controls each change the coder.

| control | checks that fail |
|---|---:|
| the ring codes the first column of each strip | 6 of 10 |
| each part of the merge also takes the cells of another part | 7 of 10 |

The check had two faults of its own at first. It copied whole limbs of 4 bytes, and lost the last bytes of a code.
Three of its checks then failed. It also gave a first column the mark of a value with no code. The first control thus
failed 3 checks, and the test of the reads passed. That test now fails there.

The proof leaves these out.

- The ring's progress: the theorems hold where a run ends, and they do not prove that it ends.
- The device: its grid runs the strips in another order, which needs the barrier of deps/base/theory/crossing.
- The step from the C to the model: the check tests it, and no proof does.

Status: proved in Lean and checked on the host. The coder did not change.

## The index of a shard in Lean (host)

A shard holds the crystals of a parent's images and then its construction set. Each part has a tag before it, with its
kind and its count of bytes. An end tag stops the shard. The file deps/arto/theory/noise_catalog/NoiseCatalog/Shard.lean models
the writer and the reader of krep_io.c, with the window of 20 bytes that the reader takes at each tag.

| theorem | what it proves |
|---|---|
| `indexed_put` | the index gives the parent, and the kind, count and place of each part |
| `part_back` | the read of a part gives the bytes that the writer put |
| `indexed_only` | the reader takes the writer's own bytes alone, and a shard has one byte form |
| `stopped_refused` | a shard that lost any of its last bytes has no index |
| `longer_refused` | a shard with bytes after its end tag has no index |
| `places_apart` | no two parts share a byte, and no place passes the size of the file |
| `walk_enough` | the walk over the tags ends, in fewer steps than the file has bytes |
| `heads_back` | each crystal's head reads back from its first 160 bytes, against the shard's base |

A write that stops early thus leaves no file that reads as a whole shard. A reader of one crystal takes two short reads
before it, one for the base and one for the head.

The check krep_shard_check runs krep_io.c over a file in memory, and it notes the place of each read. It ran 13 checks,
and 0 failed.

| what the check did | count |
|---|---:|
| shards of 1 to 24 parts that came back whole | 4,160 |
| shorter and longer forms, each with no index | 64,102 |
| shards with 1 to 3 drawn bytes put over their own | 262,144 |
| changed shards that have an index, each the writer's own bytes | 98,419 |
| shards whose base and heads read back | 4,096 |

The fourth row shows a limit. The index does not see a change inside a part. The roots in the crystals see that. The
seal beside the shard sees it too, where the flag -s wrote one.

Two controls each change the reader.

| control | checks that fail |
|---|---:|
| the reader leaves out the test that the end tag stops at the end of the file | 2 of 13 |
| the reader takes a number in more bytes than it needs | 2 of 13 |

AddressSanitizer found one fault, which is older than this entry. `krep_head_read` compares the 4 bytes of a file's
type through `memor.cmp`. That call reads whole words of 8 bytes, and its contract asks for them. The read thus
passes the end of the 4 bytes. The call masks the bytes past the count, and its answer is right.

The type now compares as one limb of 4 bytes, and AddressSanitizer reports nothing there. Five TIFF and FITS parents
keep the same crystals and sets, byte for byte, and each source comes back.

The proof leaves these out.

- The disk: a read that fails gives an error in the C, and the model has no such read.
- The bytes inside a part: the crystal has its own proofs, and the construction set has none yet.
- The checks of a crystal's head: deps/arto/theory/noise_catalog/NoiseCatalog/Head.lean has them.

Status: proved in Lean and checked on the host. The format and the reader did not change.

## The construction set in Lean, and a fault of its reader (host)

A construction set holds what writes a parent's file around its samples: six tables, the members' names and their side
bytes. The file deps/arto/theory/noise_catalog/NoiseCatalog/Construction.lean models its writer and its reader in krep_io.c. It
joins them to the proof of the byte coder in Bytes.lean.

| theorem | what it proves |
|---|---|
| `set_back` | a set reads back as the tables, names and side bytes that the writer took |
| `coded_back` | the same through the byte coder, for any parse and any model |
| `set_only` | a file that reads is the writer's head, and a code of the writer's own run |
| `stopped_refused` | a set that lost any of its last bytes does not read |
| `longer_refused` | a set with bytes after its code does not read |
| `raw_fits` | no sum of the counts passes 64 bits |
| `members_back` | each member's bytes come back from the starts that the writers make |
| `inside`, `named_inside` | in each set that reads, each member and each name lies inside its bytes |
| `starts_rise` | the starts that the writers make rise |

A set has many byte forms, as a shard does not. Two parses of one run give two codes, and both decode to that run.

The check krep_construction_check puts sets through krep_io.c and the byte coder. It ran 7 checks, and 0 failed.

| what the check did | count |
|---|---:|
| sets that came back whole | 1,056 |
| shorter and longer forms, each of which the reader refused | 8,328 |
| sets with one byte drawn again | 8,192 |
| of these, sets that still read, each with the writer's head and run | 2,351 |

Three controls each change the reader.

| control | checks that fail |
|---|---:|
| the reader leaves out both tests of the file's end | 2 of 7 |
| the reader leaves out the test of the last starts | 1 of 7 |
| the reader leaves out the test of starts that rise | 1 of 7 |

The proof found a fault. The reader tested the last start of each table alone, and the bridges index with each start. No
theorem could thus put the members inside the bytes. A set with one moved start showed what arto then did with it.

| file with a start at 1,000,000,000,000 | `-t` | `-d` |
|---|---|---|
| a crystal and its set | refuses it | refuses it |
| a shard, in the starts of the side bytes | refuses it | refuses it |
| a shard, in the starts of the names | refuses it | ends on a bus error |

The roots stop the first two. The decode of a shard names its file before it tests a root.

`krep_construction_parse` now refuses a set in which a start passes the one after it. The format is the same. arto
refuses both shards of the table in `-t` and in `-d`, with an error and no fault.

Files with good starts still read. Five TIFF and FITS parents and a FITS shard of three images give the same files as
before. Each source comes back byte for byte. The organoid zarr, a shard of 10 crystals, does too.

The proof leaves out the reads of the disk, the room of the pool, and what each bridge does with the side bytes.

Status: proved in Lean and checked on the host. The reader refuses starts that fall.

## The writers of the bridges over damaged construction sets (host)

A bridge writes a parent's file from the elements and the words of a construction set. The set comes from a file. A
damaged or crafted set can thus name any size and any place. The roots carry no key, and the CRC-32 of a file comes
after its bytes. Each writer must check a word before it uses that word.

A read of the four writers and a harness of changed sets both looked for a word that no check bounds. The harness takes
a real file through a bridge's own reader. It changes 1 to 3 words or bytes of the set, and then calls the writer. Each
cell of its pool ends at an unmapped page, and an overrun thus faults at its own place. The address sanitizer leaves
MMgr alone, and MMgr makes each copy here.

| writer | fault | found by |
|---|---|---|
| FITS, a plain image | wrote past the file's cell where the image lies past the file's end | both |
| DICOM, a lossless JPEG frame | wrote past the member's cell where the bytes before the frame pass the member | both |
| TIFF, the layout of a file | read past the set where an early gap uses the room of a later hole | harness |
| zarr, a tile of a grid | read past the tile where a chunk's record names another element or rank than its image | both |
| zarr, the table of open chunks | cleared the entry past its 64, which is its own count | read |
| the caller of the FITS, TIFF and DICOM writers | took a cell of no bytes for a size of 2^64 - 1 | harness |
| zarr, the coded bytes of a chunk | the same wrap | read |

The first fix of FITS was not whole. A run of 1,020,000 sets still gave 20 faults, all from the wrap in the caller.

| build | changed sets | faults |
|---|---:|---:|
| before the fixes, 6,000 sets of each of 34 pairs of writer and file | 204,000 | 363 |
| after them, the same seed, 9,000 of each | 306,000 | 0 |
| after them, another seed, 60,000 of each | 2,040,000 | 0 |

The fault of the zarr table needs no damaged set. A store of 65 raw chunks across y and x went in under a budget of
2,000,000 bytes, less than one chunk takes. Each slab then opens every chunk. Three stores differ in their chunks alone.

| chunks across y and x | before | after |
|---|---|---|
| 64 | codes, and comes back byte for byte | the same bytes |
| 65 | refused with an error of logic, after the write past the table | refused with an error of room |
| 81 | refused with an error of logic, after the write past the table | refused with an error of room |

The writer no longer damages its memory. It still refuses the last two stores, which are good. The limit of 64 waits for
a decision.

The checks of the four formats now hold rows for these faults. The old code fails those rows alone.

| check | rows | failed, new code | failed, old code |
|---|---:|---:|---:|
| fits_read_check | 338 | 0 | 30 |
| dicom_write_check | 63 | 0 | 4 |
| tiff_bridge_check | 276 | 0 | 1 |
| zarr_shard_check | 18 | 0 | 3 |

No row holds the wrap in the caller, which the harness alone covers. The harness is scratch code outside the tree. A
sum over its cases is no proof, and the writers have no Lean model yet.

Status: fixed and checked on the host. The limit of 64 open chunks is open.

## The bridges in Lean (host)

Bridge.lean models the layout loops of three writers: TIFF, FITS over plain images, and DICOM over a coded frame. Each
loop copies the bytes that the set keeps, and puts the crystal's bytes in the holes between them. The words come from a
file, and the model's differences thus wrap at 64 bits as in C. The model lists the copies, those before a refusal too.

| theorem | says |
|---|---|
| laid_cut | a file less its holes, with the holes' bytes put back, is the file |
| tiff_inside, fits_inside, dicom_inside | for any words, each copy stays inside its source and its cell |
| tiff_back, fits_back, dicom_back | the writer takes the set of a file, and the file comes back over any old bytes |
| outside_same | before the chunks are back, each TIFF byte outside the holes is the file's own |
| turn_back | the byte order and the sign bit of a FITS word come back from its element |
| tiff_unchecked, fits_unchecked, dicom_unchecked | without its new test, each loop makes a copy past its bytes |

A grid of small sets went through the C writers and through the model. The words include 2^63, 2^64 - 2 and 2^64 - 1. Each
set gives a cell of 12 bytes, and the two outputs must match in every byte, for a set that the writer refuses too.

| writer | sets | sets with a copy | cells that differ | the same, new tests out of the model |
|---|---:|---:|---:|---:|
| TIFF | 325,507 | 7,651 | 0 | 5,211 |
| FITS | 2,450 | 386 | 0 | 280 |
| DICOM | 560 | 91 | 0 | 56 |

The grid has one FITS leaf at most, and its sets are no real files. The writers thus refuse each of them after the layout.
The harness of the entry before this one covers real files.

The model takes three things as given. The walk of the FITS headers answers yes or no. The DICOM frame coder stays in the
room that it gets. The TIFF chunks go back into the holes that the table names. FITS tiles, the grids of FITS and TIFF, and
zarr have no model yet.

Status: proved, with the axioms propext, Classical.choice and Quot.sound at most. The grid is scratch code.

## The open chunks of a zarr writer without a limit of 64 (host)

A zarr writer kept a table of 64 open chunks, and it refused a good store that needs more. The table is now a cell that
the writer takes at its start. Its size is the most chunks that a grid of the set keeps open at one time.

The count comes from the record of each chunk. Up to the first axis where a tile cuts a chunk, a tile meets whole chunks.
A row of tiles on that axis meets the chunks across it, and every chunk on each later axis. The count stops at the
members of the set. A damaged set thus names no larger table, and a set with more chunks than its grid gives an error.

The choice of the tiles is as it was, and a shard of 64 chunks has the same bytes as before.

| store | budget | open chunks | bytes that they hold | bytes that the run needs | peak of the process, KiB | result |
|---|---:|---:|---:|---:|---:|---|
| 64 raw chunks | 2,000,000 | 64 | 16,777,280 | 17,846,485 | 19,984 | back byte for byte |
| 65 raw chunks | 2,000,000 | 65 | 17,039,425 | 18,108,937 | 20,496 | back byte for byte |
| 81 raw chunks | 2,000,000 | 81 | 21,233,745 | 22,307,931 | 24,080 | back byte for byte |
| 48 raw chunks of 2 MiB | 10,000,000 | 48 | 100,663,344 | 109,067,892 | 67,808 | the pool refuses it |
| the same | 120,000,000 | none past a tile | | | 119,168 | back byte for byte |

The old writer refused the stores of 65 and 81 chunks. Now arto prints a note where the open chunks, the set and a tile
pass the budget. The note gives the bytes that the run needs, and it comes before the first crystal.

The pool has 67,108,864 bytes at least, whatever the budget. Open chunks past the budget thus fit where the budget is
small. Past the pool the run ends with an error. The store of 48 chunks got there after 25 seconds. A larger budget
codes that store.

| check | result |
|---|---|
| each grid of three axes with sizes, chunks and tiles of 1 to 4 | 64,000 grids go through to their end |
| the same with the count of a misaligned tile one too small | fails |
| the same with a tile of many whole chunks counted as one | fails |
| damaged sets on ten pairs of writer and store, 20,000 each | 200,000 sets, 0 faults |
| the organoid store from its older shard | back byte for byte |

This settles the limit that the entry on damaged construction sets left open.

Status: in the code, with the note in docs/arto.md.

## The table of open chunks in Lean (host)

Grid.lean models the tiles of a zarr image, the count that sizes the table of open chunks, and the table. It holds for
any count of axes, and for any size of an axis, a chunk and a tile that the reader takes. The check of the entry before
this one covers small grids of three axes alone.

| theorem | says |
|---|---|
| box_digits | the odometer of the C gives a tile's place on each axis |
| meets_count, whole_count | the products of the C count a chunk's elements in a tile, and in the array |
| open_bound | the count bounds the chunks that a grid keeps open at one time |
| count_is, count_fits | the loop of the C gives that count, or the chunks of the side where they are fewer, and no product wraps |
| image_ends | no chunk finds the table full, each chunk goes to its file whole and one time, and the table ends empty |
| small_table | a table one entry smaller refuses a good grid of three chunks |

The C and the model ran over the same small grids. Each gave the size of the table, then the open chunks and the ended
chunks after each tile.

| | count |
|---|---:|
| grids | 64,000 |
| tiles | 438,976 |
| numbers that differ | 0 |

The model counts the elements of a chunk, and does not hold them. The copy of a tile's box into a chunk has no model, and
neither has a chunk that streams to its coder. The model takes the chunks of a side as distinct chunks of one grid. A
damaged side may break that, and the C then gives an error at the end of the table.

Status: proved, with the axioms propext, Classical.choice and Quot.sound at most. The run against the C is scratch code.

## The copies of a tile into its chunks in Lean (host)

The entry before this one counts the elements of a zarr chunk. Here Grid.lean also models their values, with the copy
loop of zarr_shard_box_copied. It holds for any count of axes and any element.

| theorem | says |
|---|---|
| mem_box | the box of a tile and a chunk has the places that both have, and no other |
| odometer_walks | the loop starts at the first place of a box and walks each place of it in order |
| runs_same | the runs copy the same pairs of places as a copy of one element at a time |
| runs_inside | each run stays inside the bytes of the chunk and of the tile |
| chunk_filled | after the tiles, each element of a chunk is the element of the array, or the fill value past its end |
| fits_places | the row and column sums of fits_shard_tile are the places of the model, for any side |
| fits_filled | the tiles of a FITS grid give each element of the image back at its place |

The C and the model ran over the same small grids. In the C, a c axis went first, between the others, last, or not at
all. Each wrote the bytes of every chunk. A control took the stride of a whole tile where the end of the array clips it.

| | count |
|---|---:|
| grids | 64,000 |
| chunks | 357,911 |
| bytes | 3,112,136 |
| bytes that differ, the C | 0 |
| bytes that differ, the control | 108,416 |

The model has no c axis: the run of the C covers it, and the proof does not. The FITS part rests on a reading of its C,
and no run compares the two. The CRC of a FITS file, which the writer folds from the rows of the tiles, has no model. A
TIFF writer codes its chunks again from the tiles, and has no model here.

Status: proved, with the axioms propext, Classical.choice and Quot.sound at most. The run against the C is scratch code.

## The CRC-32 of a file and of a FITS grid in Lean (host)

The entry before this one left two gaps in the FITS part: the CRC had no model, and no run compared the C. Crc.lean now
models zip_crc.c, and Grid.lean models the fold of a FITS grid. Both hold for any count of bytes, and for any grid.

| theorem | says |
|---|---|
| fast_is | the loop of eight bytes a step through the tables gives the CRC of its bytes |
| continue_is | a file read in parts takes the CRC of the whole |
| shift_is | the squares of zip_crc_shift give x to the power of eight times the count |
| combined_is | the CRC of two runs of bytes comes from the CRC of each and the length of the second |
| fits_crc | the fold over the rows of the tiles gives the CRC of the file up to the end of the image |
| fits_pieces_once | one row of one tile sets each entry that the fold reads |

The tables of the C are data, and a proof cannot read them. The run compares each entry with the model. It also drives
fits_shard_tile over small grids. Some tiles have one value, and an element has one byte or two. The run
compares each call of the sink in turn, the image and the CRC. A control folds a whole side for the last piece of a row.

| | count |
|---|---:|
| entries of the tables | 2,048 |
| sample CRCs of bytes | 400 |
| sample CRCs of two runs | 400 |
| grids | 600 |
| tiles | 1,764 |
| bytes that differ, the C | 0 |
| grids with a wrong CRC, the control | 400 |

The turn of the elements into the byte order of the file has no proof, and the run covers it for two bytes. The flip of
the top bit was off in the run. FITS tiles with a codec of their own have no model yet.

Status: proved, with the axioms propext, Classical.choice and Quot.sound at most. The run against the C is scratch code.

## A FITS tile whose integers are wider than its elements (host)

The read of the C for a Lean model of compressed FITS tiles found this fault. The reader marks a tile that the bridge can
code again. It coded the integers of the decoder for that test, and the bridge codes the elements of the image. A Rice
stream with BYTEPIX 4 may hold an integer past an image of 16 bits, and the element then keeps its low bits alone.

arto rebuilds each file at the ingest. It thus refused such a file, and wrote no crystal that a bridge cannot turn back.
The reader now codes what the element keeps, and a tile that does not come back stays in the side bytes.

| check | before | after |
|---|---:|---:|
| fits_read_check, rows that fail of 395 | 4 | 0 |
| real and made files with compressed tiles, 668 | 1 refused | 0 refused |
| of the 667 others, files with another crystal or set | | 0 |

The first form of the fix read each element back from the image. The time is for the read of one image of 180,000 bytes
with H-compress tiles, the middle of the runs in microseconds.

| reader | time |
|---|---:|
| before | 590 to 599 |
| the element read back | 627 to 629 |
| a mask of the integer | 590 to 600 |

Refuted: the element read back, for its time. The mask gives the same integers.

Status: in the reader, with three new rows in the check.

## The compressed tiles of FITS in Lean (host)

Tiles.lean models the path of a compressed FITS tile, from the reader to the bridge. It holds for any count of axes, any
tile, and any coder that gives the same bytes for the same integers. A tile may be longer than its axis.

| theorem | says |
|---|---|
| got_put | the bridge reads from an element the integer that the mask of the reader gives |
| offsets_are | the odometer of the C gives the place of each pixel of a tile in the image |
| tiles_apart, tiles_cover | each element of the image is one pixel of one tile |
| image_got, image_raw | the bridge reads from the image what the reader tested, in any order of the tiles |
| tiled_back | the bridge gives the table and the heap back byte for byte |
| unmasked_fails | the integer 40,000 in 2 bytes, as the entry before this one found it |

The C and the model ran over small tilings of three axes, and over integers at each width of an element. A control takes
the whole tile where the C takes its count in the carry of the odometer.

| | count |
|---|---:|
| tilings | 10,000 |
| tiles | 44,100 |
| pixels | 225,000 |
| integers | 80,000 |
| bytes that differ, the C | 0 |
| bytes that differ, the control | 69,810 |

The coders have no model: Rice, PLIO and H-compress are functions here, and the reader tests each tile. The proof takes
the sort of the holes and its check as one condition on their order. It also takes the size of each axis above zero.

Status: proved, with the axioms propext, Classical.choice and Quot.sound at most. The run against the C is scratch code.

## The tiles of a TIFF array in Lean (host)

Pages.lean models the grid of tiff_shard.c: the tiles of an array, and the chunks of each page that a tile holds. It
holds for any page, any chunk, any tile of whole chunks, and any group of pages. Crc.lean takes the loop over the gaps.

| theorem | says |
|---|---|
| tiles_same | the count of tiles that the record takes from the chunks is the count of the grid |
| chunks_once | the tiles write each chunk of each page, one time |
| sample_back | a sample of a chunk comes from the place in the tile that holds that sample of the array |
| tile_covered | the chunks of a tile fill it whole |
| constant_is | a tile that the record gives one value holds that value at each place |
| fitted_room | a tile stays within the square of samples that the budget gives |
| gapped | the CRC over the gaps and the chunks in turn is the CRC of the file |

The C and the model ran over the same small arrays. A control takes the height of the page for the rows of the tile.

| | count |
|---|---:|
| arrays | 5,766 |
| tiles | 30,250 |
| tiles of one value | 16,623 |
| chunks | 101,150 |
| samples | 172,494 |
| bytes that differ, the C | 0 |
| bytes that differ, the control | 29,304 |

The run covers the write of a chunk from its tile. It does not cover the read of a tile, whose C has the same sums. The
model does not cover the coders of the chunks, or the samples past the end of the image. It does not cover the overviews
that derive from the array. The writer checks the order of its chunks against the holes, and the proof takes that order.

Status: proved, with the axioms propext, Classical.choice and Quot.sound at most. The run against the C is scratch code.

## The length of the code against its model in Lean (host)

Length.lean sets the length of kcr's code against the ideal length of its model. The weight of a list of decisions is the
product of the chances that the model gave them. The ideal code has the length of the logarithm of that weight. The
theorems count a code of k bytes as 256^k, and so they stay in whole numbers.

| theorem | says |
|---|---|
| weights_whole | the weights of all lists of n decisions sum to 65,536^n |
| put_length | the bytes of the code take 4 at most over the ideal, and each 0 adds a factor of 257 / 256 at most |
| encode_length | the same for the stored code, after the coder drops its zero bytes at the end |
| better_model | a model that gives a list 256^m times the weight lowers the bound by m bytes |
| lists_short | under any code, fewer than one list in 255 goes in one byte less than its bits |

A formula of the catalog must show what better_model asks: more weight on the data. The limit on random data is
lists_short, and it holds for any lossless code.

The split of the range takes the floor of range / 65536. I tried the full product in 64 bits in its place. The runs take
30,000 decisions that each model draws from its own chances. Chance is the chance of a 0, in 1/65536.

| chance | ideal bytes | stored, the C | stored, the full product |
|---:|---:|---:|---:|
| 32 | 21 | 21 | 21 |
| 1,000 | 413 | 413 | 413 |
| 6,554 | 1,766 | 1,765 | 1,765 |
| 32,768 | 3,750 | 3,750 | 3,750 |
| 58,982 | 1,796 | 1,796 | 1,796 |
| 64,880 | 303 | 303 | 303 |
| 65,471 | 35 | 35 | 35 |
| 65,504 | 28 | 28 | 28 |
| a new one each time | 2,710 | 2,710 | 2,710 |

The full product gains nothing here, and I refute it. A 0 loses to the floor, and a 1 gains it back. Only a better
model can shorten the code by more than those few bytes.

The check took 297 lists: the nine models above, eleven lengths, and lists of drawn decisions, of 0 alone and of 1 alone.
The model in Lean gives the length of the C on each of the 270 lists that it ran. The bound holds on all 297. A control
splits the range by 1/4096, and it breaks the bound on 7.

The bound takes the chances as given. It says nothing of how fast a model learns them.

Status: proved, with the axioms propext, Classical.choice and Quot.sound at most. I refute the full product.

## Seven noise categories and the readout of a detector (host)

The catalog takes seven categories more, and it holds 45. The C table equals the Lean on all 45 rows.

| category | source |
|---|---|
| the 1/f bands of each output | Rauscher 2015, arXiv 1509.06264; CEERS, arXiv 2211.02495 |
| the noise of the column parity, ACN | Rauscher 2015, arXiv 1509.06264 |
| the reset over an integration | the kTC draw that the reads of one integration share |
| persistence | the WFC3 handbook; Tulloch 2019, arXiv 1908.06469 |
| the charge transfer trail | Massey 2010, arXiv 0909.0507 |
| brighter-fatter | Astier 2019, arXiv 1905.08677 |
| the uneven steps of a converter, DNL | the histogram test of a converter |

Groups.lean and Causal.lean hold two general formulas. One takes a value from each group of samples, under any split into
groups. The other predicts each sample from the samples before it, under any predictor. Both give every sample back. Five
formulas of the new categories come from the two, and no reader of arto reads them yet. In Lean, median_least says that no
other value gives a group a smaller sum of distances than its median.

The prices below are the bytes of crystals under the price of the sieve. Each form is a scratch array, and the price
counts its pages and its bands. No restore ran on these arrays.

The first set is jwst_nircam: 100,663,296 bytes, two integrations of six reads, four outputs. Each row adds one term to
the mean image, whose page takes 5,874,771 bytes.

| term after the mean image | term | rest | both |
|---|---:|---:|---:|
| none | 0 | 36,152,928 | 36,152,928 |
| the mean of each row | 14,233 | 36,383,312 | 36,397,545 |
| the mean of each row of each output | 63,413 | 36,463,960 | 36,527,373 |
| the median of each row | 10,721 | 36,088,040 | 36,098,761 |
| the median of each row of each output | 38,661 | 36,002,824 | 36,041,485 |
| the same with the parity of the columns | 78,117 | 36,006,200 | 36,084,317 |
| the median of 8 parts of each row | 90,729 | 35,985,252 | 36,075,981 |
| the median of 16 parts of each row | 199,065 | 35,965,964 | 36,165,029 |
| one level for each frame | 199 | 36,124,616 | 36,124,815 |

The means cost more than no term, and the medians save. The four outputs of the detector give the best split of the row.
I refute the parity term on this set: it costs 42,832 bytes over the bands of the outputs.

Six ramps more come from AstroCompress. The first four are the middle file by name of each of four detectors, between 50
and 110 million bytes. They come from two exposures. The last two are the files with more than one integration in a
sample of 57 headers. The totals below hold every page and band.

| ramp | integrations x reads | mean image | with bands | image of each integration | with bands |
|---|---|---:|---:|---:|---:|
| jwst_nircam | 2 x 6 | 42,027,699 | 41,916,256 | 41,307,012 | 41,185,741 |
| jw01286001001, nrcb1 | 1 x 8 | 24,060,497 | 23,304,498 | | |
| jw01286001001, nrcb3 | 1 x 8 | 24,287,281 | 23,246,286 | | |
| jw01243004001, nrca2 | 1 x 10 | 29,946,962 | 28,756,642 | | |
| jw01243004001, nrca4 | 1 x 10 | 29,417,009 | 28,470,270 | | |
| jw01410077001, nrcb2 | 2 x 5 | 34,776,874 | 34,641,495 | 33,404,016 | 32,220,224 |
| jw02204001001, nrcb2 | 3 x 3 | 34,905,646 | 34,901,683 | 36,406,593 | 36,402,402 |

The bands save on all seven, from 3,963 bytes to 1,190,320. The image of each integration saves on two of three. On the
ramp of 3 x 3 its two added pages take 7,310,039 bytes, and the rest falls by 5,810,864. A reader must thus go by price.
On jwst_nircam, the images made again from the frames without their bands save 1,784 bytes more.

On one frame alone no mean image exists. The parity of each output then saves 9,434 bytes on JWST, and the bands cost
6,401. On HST ACS both cost more than the source.

The ranks at each site win on HST ACS and Keck LRIS. The guess of the entry above gave that to separate readouts. The
controls split the samples in ways that no readout does. Each part ranks its samples in a table of its own.

| split | Keck LRIS | HST ACS |
|---|---:|---:|
| none, one table | 18,692,625 | 46,621,529 |
| the sites, 2 x 2 | 18,675,481 | 46,657,973 |
| four bands of rows | 18,661,713 | 46,596,249 |
| four diagonals | 18,676,949 | |
| four parts at random | 18,671,137 | 46,657,097 |
| the sites, 4 x 4 | 18,671,653 | 46,688,381 |
| 8 bands of rows | 18,646,029 | 46,589,425 |
| 16 bands of rows | 18,638,205 | 46,588,665 |
| 32 bands of rows | 18,647,789 | 46,588,925 |

I refute the guess. Parts at random do better than the sites on both sets, though by 876 bytes alone on HST ACS. There,
one table for all the samples also does better than the sites. The bands of rows do best, and 16 of them give
the least on both sets. Against the sites they save 37,276 bytes on Keck and 69,308 on HST. The cause of the gain stays
open.

The bounds of two more categories are estimates from the counts, with no coder.

| category | set | bytes that it could save |
|---|---|---:|
| the charge transfer trail | hst_acs | 116 |
| the charge transfer trail | keck_lris | 19 |
| the uneven steps | ccd_flat | 237,979 |
| the uneven steps | ccd_bias | 157,910 |
| the uneven steps | ccd_dark | 150,932 |
| the uneven steps | ccd_light | 40,659 |
| the uneven steps | hst_acs | 18,217 |
| the uneven steps | keck_lris | 16,585 |

I refute the trail as a term on these two sets. The uneven steps need a prior on the value itself in the coder, and that
stays open.

Status: the catalog and the proofs are in the tree. Three readers stay open: the bands of the outputs, the image of each
integration, and the ranks in bands of rows.

## Three readers in the sieve, and why the sieve is slow (host)

The three readers of the entry above are in the noise catalog and in `arto -N`.

| reader | how its count goes |
|---|---|
| the median of each row of each output | the least price of 1, 2, 4, 8 and 16 outputs on a crop of the rows |
| the mean image of each integration | the axes of the file, or the least price |
| the ranks in bands of rows | 16 bands, priced against one table |

The sieve keeps a term only where it saves bytes. The tables below give the end bytes of whole runs. Each run restored
every sample.

| set | crystal alone | old sieve | new sieve |
|---|---:|---:|---:|
| sdss_cube | 3,875,935 | 3,823,175 | 3,808,539 |
| keck_lris | 18,725,559 | 18,675,513 | 18,626,203 |
| ct_torso | 13,926,579 | 13,756,831 | 13,753,718 |
| ccd_light | 25,593,394 | 25,511,233 | 25,511,233 |
| jw01286001001 | 30,509,791 | 24,042,235 | 23,304,470 |
| jw01410077001 | 40,726,280 | 34,724,176 | 32,958,360 |
| jw02204001001 | 39,740,192 | 34,905,648 | 34,878,019 |
| hst_acs | 47,694,467 | 46,621,537 | 45,314,348 |

Seven sets end in fewer bytes, and ccd_light ends the same. No set ends in more. The next table gives the wall time and
the peak memory of the same runs, one at a time on a quiet Pi 5.

| set | old, ms | new, ms | old, KB | new, KB |
|---|---:|---:|---:|---:|
| sdss_cube | 104,580 | 148,430 | 65,504 | 71,648 |
| keck_lris | 332,960 | 582,290 | 462,736 | 227,728 |
| ct_torso | 414,900 | 576,760 | 250,112 | 260,896 |
| ccd_light | 610,110 | 883,190 | 384,480 | 393,696 |
| jw01286001001 | 642,660 | 1,151,260 | 333,664 | 367,968 |
| jw01410077001 | 706,620 | 1,206,040 | 377,632 | 412,944 |
| jw02204001001 | 708,880 | 1,249,350 | 566,112 | 435,824 |
| hst_acs | 1,286,480 | 2,196,880 | 667,664 | 735,760 |

The new sieve takes more time on every set, since it prices three readers more. The peak falls on keck_lris and
jw02204001001, and it rises on the other six.

### The choice of the counts

The first check prices the outputs on 256 rows of each ramp. It gives the bytes of the pages, the bands and the rest.

| ramp | 1 | 2 | 4 | 8 | 16 |
|---|---:|---:|---:|---:|---:|
| jwst_nircam | 4,549,555 | 4,549,268 | 4,541,032 | 4,545,476 | 4,557,092 |
| r0 | 2,282,462 | 2,259,958 | 2,193,347 | 2,196,883 | 2,197,979 |
| r1 | 2,283,390 | 2,248,386 | 2,159,699 | 2,162,127 | 2,166,555 |
| r2 | 3,003,319 | 2,982,234 | 2,839,339 | 2,841,231 | 2,844,899 |
| r3 | 2,937,534 | 2,910,122 | 2,825,695 | 2,827,755 | 2,835,207 |
| r4 | 3,626,575 | 3,624,959 | 3,619,588 | 3,621,516 | 3,628,880 |
| r5 | 3,608,955 | 3,610,119 | 3,611,024 | 3,615,172 | 3,625,352 |

Four outputs win on six of seven ramps. On jwst_nircam the crop gives the four counts of the full prices the same order.

The second check prices the rest of the ranks in 1 to 64 bands. It leaves the tables out.

| set | 1 | 4 | 8 | 16 | 32 | 64 |
|---|---:|---:|---:|---:|---:|---:|
| ccd_bias | 21,886,779 | 21,884,975 | 21,884,271 | 21,883,763 | 21,883,294 | 21,883,542 |
| ccd_flat | 41,497,816 | 41,481,614 | 41,476,418 | 41,476,174 | 41,483,418 | 41,495,522 |
| ccd_light | 25,537,882 | 25,570,875 | 25,554,768 | 25,560,692 | 25,562,792 | 25,560,252 |
| sdss_cube | 1,537,419 | 1,537,248 | 1,537,072 | 1,536,888 | 1,538,024 | 1,541,221 |
| ct_torso | 5,077,835 | 5,077,975 | 5,076,751 | 5,076,696 | 5,077,841 | 5,081,897 |
| jwst_nircam | 8,654,293 | 8,652,765 | 8,654,461 | 8,659,565 | 8,668,577 | 8,684,093 |

With Keck LRIS and HST ACS, 16 bands give the least or come within 469 bytes on six of eight sets. They lose 5,924
bytes to 8 bands on ccd_light, and 6,800 to 4 bands on jwst_nircam. One table does best on ccd_light. The sieve prices
that one table too.

The third check puts the mean of each integration against its median. Both prices hold the pages and the rest.

| ramp | mean | median |
|---|---:|---:|
| jwst_nircam | 41,307,012 | 42,837,957 |
| jw01410077001 | 33,404,016 | 34,346,500 |
| jw02204001001 | 36,406,593 | 35,403,216 |

The mean stays. The median wins on the ramp of 3 x 3 alone, and there one image over all frames beats both.

### The shape of the rank tables

The first full run of the new sieve took 1,147,264 KB at its peak on keck_lris, against 462,736 KB for the old one. A
trace of the peak after each line of the report puts both of its jumps at the rank tables. The sieve gave the tables to
kcr as one row, and one long row costs kcr most of that memory.

I tried the tables of 16 bands as values and as steps, in one row and in rows of a fixed width. A step is a value less
the one before it. The table gives the bytes of the crystal.

| set | values, one row | steps, one row | steps, 16 | steps, 32 | steps, 64 | steps, 128 | steps, 256 | steps, 1024 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| keck_lris | 41,786 | 35,049 | 29,581 | 29,572 | 29,576 | 30,041 | 30,513 | 33,041 |
| hst_acs | 39,786 | 35,557 | 32,924 | 32,932 | 32,912 | 33,269 | 33,705 | 35,776 |
| sdss_cube | 6,434 | 5,213 | 5,164 | 5,208 | 5,268 | 5,293 | 5,316 | 6,024 |
| ccd_light | 9,266 | 7,529 | 7,364 | 7,380 | 7,460 | 7,561 | 7,632 | 7,696 |
| ct_torso | 1,233 | 608 | 611 | 623 | 631 | 632 | 627 | 631 |

The values in rows cost more than the values in one row, on every set and at each width of 64, 256 and 1024. I refute
that shape. On keck_lris one row of values takes 1,024,576 KB, and rows of 32 steps take 6,160.

I adopt the steps in rows of 32 for the three readers of ranks. Widths from 16 to 64 come within 104 bytes of each
other on every set. In Lean, table_gaps_restore says that the steps give each table back, and that each step fits in 16
bits.

### Why the sieve is slow

One run codes from 13 to 25 times the samples of its set. Each price codes three forms: the tower, the flat form and the
bytes. One price of a crop of sdss_cube, 512 x 512, takes this time on a quiet machine.

| form | milliseconds |
|---|---:|
| tower | 1,268 |
| flat | 1,956 |
| bytes | 7,339 |

The byte form codes in blocks of 2 MiB, one on each worker. The flat form is one job on one core, at any size. The sieve
ran the forms in turn, and three cores stood idle through the flat form.

I tried four ways to spend less. The crops hold two frames of 1024 x 1024 at most. Each program ran twice, and the
table gives the wall milliseconds of both runs.

| crop | in turn | side by side | side by side with an early stop |
|---|---:|---:|---:|
| sdss_cube | 44,510 and 44,070 | 35,640 and 35,590 | 34,590 and 34,550 |
| keck_lris | 59,030 and 59,220 | 56,900 and 56,890 | 56,680 and 56,690 |
| jwst_nircam | 63,240 and 63,380 | 51,210 and 51,190 | 51,260 and 51,170 |
| ccd_light | 55,640 and 55,520 | 42,150 and 42,110 | 42,070 and 42,210 |

- Side by side: the byte form codes on the workers while the flat form codes. It saves on all four crops, and I adopt it.
- An early stop: a coder stops once its code passes the bytes of the tower. It saves 1,050 milliseconds on sdss_cube
  and 220 on keck_lris. On the other two it saves less than two runs differ. I refute it, and kcr stays as it is.
- The tower alone as the price: it changes a choice on 3 of 7 crops. I refute it.
- No second look at a term that costs bytes alone. The row bands of jw01410077001 save 34,969 bytes in the second pass,
  and this rule loses them. I refute it.

All three programs of the table give one report on each crop.

The first speed test is void. A script of mine compiled the programs with clang and no link-time optimization. The
repository compiles with gcc and link-time optimization. The byte coder took about 9,500 milliseconds in the one and
7,300 in the other. The tables here use the flags of the repository for every program. The bytes came out the same.

### The checks

- The Lean package builds its 47 jobs, with the axioms propext, Classical.choice and Quot.sound at most.
- The C table equals the Lean on all 45 rows.
- The host test passes, and it catches all six faults that I put in.
- A made file of 2 integrations, 6 reads and 4 outputs gives those counts back. It goes from 331,975 to 270,355 bytes.
- A made file of 5 integrations goes from 621,755 to 509,420 bytes.
- In 8 tiles, a made file takes 275,736 bytes. The sieve without the readers takes 324,380.
