# Viewers

Each is a Python builder plus an HTML template. The builder computes its numbers and passes them to
`generate_template.py`. That writes them into the template's one data placeholder as a JSON literal, and inlines
the shared tools that the template names. It emits a single self-contained file: no server, no install, no fetch
at run time. Standard library only.

## What is general and what belongs to this tree

The general ones take their input as an argument and open nothing else. They are the toolkit
candidates. The rest hardcode a path into this repository and are examples of the pattern
instead of tools:

| general                           | reads                                       |
| --------------------------------- | ------------------------------------------- |
| `build_blob_view.py`              | any file you name                           |
| `build_field_view.py`             | any long-format table you name              |
| `build_chart_view.py`             | any table you name                          |
| `build_plot_view.py`              | an expression you type                      |
| `build_sound_view.py`             | a wav you name, or its own generated signal |
| `build_sweep_view.py`             | the same, swept across analysis settings    |
| `build_shapes_view.py`            | nothing; the page samples every shape       |
| `dsp.py` `exact.py` `settings.py` | shared, no inputs of their own              |
| `generate_template.py` `toolbox/` | shared, no inputs of their own              |

| stays here                                                           | why                                          |
| -------------------------------------------------------------------- | -------------------------------------------- |
| `build_voxel_view.py` `build_shadow_view.py` `build_sources_view.py` | open `build/bench/*.csv`, which `utils/bench/bench_sac.ps1` writes |
| `make_shadow_figure.py`                                              | opens `build/bench/shadows.csv`              |
| `build_step_view.py`                                                 | traces SHA-256, which is this tree's subject |

The check opened each one, and never used a pattern. `make_shadow_figure.py` reads as general to a
grep for `build/bench`, because it builds the path with two nested `dirname` calls. It is not general.

## Opening state

Every general generator takes `--set key=value`, repeatable. A caller asks for a view, and does not
publish one with a list of the controls to move. An unknown key exits with the list of known ones.
Otherwise a typo is silent, and the page just opens wrong.

```
python build_blob_view.py file.bin --set shape=hilbert --set spin=0.3 --set theme=dark
python build_field_view.py data.csv --set floor=20 --set order=64 --set contrast=0.35
```

Settings cover the step and representation, the transform, the overlay, the ramp and contrast, and box
opacity. They also cover the observer as yaw, pitch and distance, and spin in turns per minute.

## Solids

```
python build_blob_view.py FILE                 any binary, eight readings of its bytes
python build_field_view.py TABLE.csv           any long-format table
python build_plot_view.py "sin(x)*cos(y)"      an expression over a grid
```

All three write the same page: the data as a mesh you turn, 32 representations, 9 transforms.
Height and color are the value.

The readouts box holds the distribution. Drag it to select a range, click for one bin; matching
cells light up with a count and a share. Click a cell in the object, and the page marks its value on the
distribution.

## Flat charts

```
python build_chart_view.py TABLE.csv
python build_chart_view.py TABLE.csv --x time --y temperature pressure
python build_chart_view.py long.csv --split sensor --y value --type scatter
```

Line, scatter, step, bar, area. Hover reads the nearest point, drag zooms x, double click resets,
series toggle off, y switches to log. It prints which columns it chose, and thus shows a wrong guess.

## One hash

```
python build_step_view.py --bit 96
```

Two SHA-256 traces, a message and the same message with one bit flipped, every intermediate retained.

## One generator, one toolbox

```
python generate_template.py foo_view_template.html --data foo.json --out foo_view.html
python generate_template.py --verify foo_view.html
python generate_template.py --check
```

A page is a template plus the tools it names. `generate_template.py` reads `<!--TOOL name-->` lines from the
template, resolves what each tool requires from `toolbox/manifest.tsv`, and inlines every piece into one file under
a label naming its toolbox path. `--verify` holds each labeled piece in a built page to its toolbox file byte for
byte. The generator and the toolbox import nothing else from this tree.

| toolbox          | holds                                                                                  |
| ---------------- | -------------------------------------------------------------------------------------- |
| `theme.css`      | the dark and light themes and the one set of controls: buttons, fields, sliders, switches, folding sections |
| `ui/toolbar`     | the floating toolbar: a menu button that grows into folding sections of controls       |
| `ui/bar`         | the bar the blob viz units mount: one control per setting, from the schema `settings.py` writes |
| `core/watch`     | the frame watch every looping page runs under, read in one call as `window.__loopHealth` |
| `core/`          | the device, bind groups and streaming, the sine table and angles, the settings scheme, the clock with vsync, 4 by 4 matrices |
| `volume/`        | the `.vbo`/`.ibo` object, its compaction kernels and the shared drawing code           |
| `shapes/`        | run boxes, lines, the 2D map, smooth blobs, every parametric surface and transform, the Hilbert and Morton curves, a harmonic field, a float mesh |
| `copyright.html` | the line every built page carries, stamped by `generate_template.stamp`                |

Every template here builds this way, and every page that draws frame by frame passes its loop to `core/watch`.
The engine view, the shapes gallery and the blind directions take their look and their controls from the toolbox
as well:

```
python ../cell_tracking/maint/build_engine_view.py
python build_shapes_view.py --set shape=klein --set transform=twist
python build_blind_view.py --degree 8 --count 256
```

The gallery draws each shape that the toolbox makes on the shared core. That is each surface under each
transform, and the curves as the paths they trace. It is also the field painted on any of them, or raised from it. The engine view and the
gallery need WebGPU, Chrome 113 or later.

Each of those two has a vsync switch, on by default. With it off, the page draws as fast as
the card finishes, and reports the frames it drew per second. The blind page sets the source weights of each singular
direction beside the boundary field they produce. It uses equal-area maps, with one scale across each direction.

The tissue room, `view/track_room.html`, comes from `track_room_template.html` with no data.
`view/serve_room.py` serves it, and passes it its samples and slices.

The engine view draws what the tracker writes. The sample is open: a mouse intestinal organoid, imaged by light-sheet
over time. It comes from "Reference OME-Zarr for 3D time-lapse light-sheet microscopy with nuclei tracking",
doi:10.5281/zenodo.22078388, under CC BY 4.0.

`fetch_open_sample.py` fetches it, and checks it against the record's
MD5. It puts its raw OME-Zarr at `build/data/source/organoid_001.ome.zarr`. Beside it go the record's nucleus
tracks in voxels as the answer key, `organoid_001.geff`. Ingest turns the image into a crystal,
`build/data/set/organoid_001/organoid_001.kcr`, reading the nuclei on channel 1 (`input.channel` in the `.cfg`).
A tracker run with an object output, `--object <directory>` or `"object"` in the `.cfg`, writes the sample's `.vbo`
(header, frames, leaves, cells, runs and the run's `.cfg`) and `.ibo` (links and edges). `base.cfg` writes them to
`build/view/data`, and `view/serve_room.py` serves that folder at `data/`, lists it at `/objects` and serves the raw
slices from the source beside it:

```
cd ../cell_tracking
python maint/fetch_open_sample.py
bash build_driver.sh
../../build/track_driver.exe --cfg base.cfg --ingest
../../build/track_driver.exe --cfg base.cfg
python ../00_blob_viz_tools/view/serve_room.py
```

Then open `http://127.0.0.1:8733/engine_view.html`.

## On representations

A representation decides where a cell sits. A join of the ends of an axis says that the last value
is next to the first. That is a period that the picture adds. The plane joins nothing. Keep the
reading that holds up when you draw it several ways.

## Boundaries

What a closed surface can hold, and what a reader can read back off it. These carry checks that fail.
Run the check before you trust the picture.

```
python sphere_field.py --check          the harmonics, the depth law, the null
python boundary_count.py --check        the area law on a sphere, exactly, to 40 dimensions
python torus_count.py --check           the same law on a flat torus, by counting lattice points
```

A source at radius r inside a ball reaches harmonic degree l as (r/R)^l. Depth sets bandwidth and
a source prints a patch of angular size about d/R however small it is. A spot on a boundary is
always wider than the thing that made it. A count of the modes that survive gives an area law.
The count goes as the surface measure over the resolution, raised to the dimension of the surface. It
never goes as the volume.

```
python build_sphere_view.py FILE        a blob written onto the inside of a scattering ball
python build_orrery_view.py             a known system inside, derived back from the boundary alone
python build_room_view.py               a dark room, a carried beam, and a shell you can pass through
```

`build_sphere_view.py` ships the placement you asked for alongside the same sources placed at
random, on the same axes. A symbol has a rareness with no choice from anyone; it does not have
a direction. Whatever supplies one is a choice, and a degree where the chosen map beats the null
is the only place worth reading.

`build_orrery_view.py` writes the interior down first, and then shows only the surface. A viewer that
draws a picture that convinces, but recovers the wrong radius, shows in the same glance. Recovery is a
harmonic-sum periodogram across six patches. A period counts where three independent axes agree on it.

`build_room_view.py` puts the reader inside, because the outside of one shell is the inside of the
next. The shell is a window to whoever is outside and a wall to everything within. Dwell sorts the
light by how long it stayed. Early light went straight, and prints an edge. Late light arrives from
everywhere, and fills the shadow that it would have cast.

### On the card

```
powershell build_pack.ps1               builds the packer, importing vcvars for nvcc
python gpu_pack.py --check              shape against shape, packed on the device
```

Spherical harmonics settle the dimension half of the area law and live only on spheres. Shape needs
a packing. The device counts, and does nothing else. The host computes each measure, constant and
verdict from closed forms that never read a count.

A packing count means something only while the gap stays well under the typical distance between two
points on the surface. Past that, the count stops as a measure of what the geometry allows. It becomes the
number of unusually distant pairs that the draw happened to hold. The tool enforces that limit and errors instead of reporting
a row outside it, which is worth more than the row.

## The mathematics

The pages are drawings of what these modules compute. A page shows what a reading
carries. The module decides what a reading can carry at all. `reading_rank.py` puts a ceiling on that,
and no amount of drawing moves it.

### sphere_field.py -- the boundary field

A source of strength `q` at radius `r` and direction `n` contributes to the boundary coefficients

```
a_lm += q K_l(r) Y*_lm(n),      K_l(r) = (r/R)^l exp(-l(l+1) tau)
```

so the map from sources to coefficients is **linear** and a field of many sources is a sum that
never needs a solution. Both factors of the kernel are diagonal in the degree: depth reweights degree
by degree, conduction does the same, and neither moves power between degrees. That diagonality is
Laplace's, and it reduces all of the physics between a source and the boundary to one number per
degree. `theory/workbooks/orior/reading-transforms.md` tabulates every transform with this property and the one that
lacks it.

Power per degree is `P_l = sum over m of a_lm^2`, invariant under all of `SO(3)` because the
degree-`l` subspace carries a unitary irreducible representation of the rotation group.

**Synthesis is separable, and the gain is large.** The sum splits into a Legendre part that depends
only on the colatitude, and a trigonometric part that depends only on the longitude. A grid therefore costs
`rows x 121 + points x 21` instead of `points x 121`: under a million multiplications where the
direct form takes twenty million.

`legendre_column` climbs the diagonal and then recurs in degree, which holds every intermediate at
unit scale. Built from factorials instead, it overflows above degree 150, and loses digits long before
that. It loses them quietly: the low degrees stay right while the fine structure goes wrong.

Also here: Gauss-Legendre quadrature, and the zonal profile and cap radius of a single source. Also
whether two sources overlap at a level, and `live_modes` against a floor that a caller supplies.

### boundary_read.py -- lit points on a boundary

The golden placement puts index `k` of `N` at height `1 - 2(k + 1/2)/N` and longitude `k gamma`, with
`gamma = pi (3 - sqrt 5)`.

**An index shift is one rigid screw.** A shift of each index by `n` advances longitude by `n gamma`,
and height by `-2n/N`. That is a rotation about the polar axis composed with a slide along it, of pitch

```
slide / turn = (-2n/N) / (n gamma) = -2 / (N gamma)
```

**independent of `n`**. One axis and one pitch therefore describe every shift amount, and the
amounts differ only in how far along the one helix they travel. Measured at `N = 256` over six
amounts: worst turn error `9.948e-14` radians, worst slide error exactly zero, pitch spread
`4.337e-19`.

**Deflection and torsion are an exact split.** A turn of the lit set by `alpha` about the polar axis
sends `a_lm` to `a_lm exp(-i m alpha)`. The magnitude `P_l` does not move. Deflection is
intrinsic, and cannot see the turn of the object. The phase `arg a_lm` moves by exactly
`-m alpha`, sign included. Torsion recovers the angle, and its sign is the handedness.

Measured:
deflection moved `2.539e-14`, torsion recovered the angle to `1.803e-13` radians.

**A face is not measure zero on this placement.** A face is measure zero for a random placement,
and the golden spiral is not random: index 0 has longitude `0 * gamma`, exactly zero. Its third coordinate is exactly zero
and it sits on the `z` face at every size checked from 64 through 4096. The shares sum to one because
the convention assigns every point to exactly one octant.

### reading_rank.py -- what a reading cannot carry

**A reading to degree `L` carries exactly `(L+1)^2` real numbers about its source, whatever the
source is.** The lit set here has 256 degrees of freedom. Where `(L+1)^2 < 256` the reading is a
linear map of rank at max `(L+1)^2` from a 256-dimensional space and its null space has dimension
at least the shortfall. Every direction in that null space is a change to the object that moves no
coefficient at all.

| degree | coefficients | rank | blind   | least retained |
| ------ | ------------ | ---- | ------- | ---------- |
| 8      | 81           | 81   | **175** | 4.365      |
| 12     | 169          | 169  | 87      | 3.818      |
| 15     | 256          | 256  | **0**   | 3.474e-3   |
| 16     | 289          | 256  | 0       | 1.524e-1   |

**Completeness of count and health of conditioning are separate properties.** Degree 15 is where
`(L+1)^2` first reaches 256, and its least retained singular value collapses three decades below the
values beside it. One degree of headroom buys a factor of 44 in conditioning.

`depth_rank` therefore reports **absent** and **present but badly conditioned** as different
outcomes, since one is a wall and the other is a bill. `gram_residual` establishes that precision is
not the limit: the basis is orthonormal to `2.2e-14` at degree 15 under exact quadrature. The
reading degree is a choice.

### boundary_count.py -- the area law, by two routes

The claim: a boundary holds a number of separable readings. Its own measure, divided by the finest
detail that reaches it and raised to the dimension of the boundary, sets that number. **Shape does not
enter**.

The test is real because the two routes share no step. One counts by a packing. It drops points on the
surface, and keeps those further than one resolution from all that it already kept. That is a direct
measure of how many distinguishable places the surface has. The other takes the measure in closed form from
the shape's own geometry. Neither reads the other.

Two faults would show up as a constant that moves. One is a packing count that tracked the volume.
The other is a shape whose corners have more readings than its faces. The checks ran on a sphere, a cube and an octahedron, and in dimensions two through six.

### torus_count.py -- the same law, exactly, on a shape that shares nothing with a sphere

Glue the opposite edges of a square. The Laplacian's eigenvalues on the result are `(2 pi / L)^2`
times the squared length of an integer vector. A count of modes below a cutoff is a count of integer
points inside a ball. Take the number of integer vectors of squared length exactly `m` in `d`
dimensions. It is the coefficient of `q^m` in the `d`-th power of the series with a term for each
square.
The count is whole numbers throughout with no transcendental in it, at any dimension.

A flat torus is not a sphere in any respect that could smuggle the answer in. It is flat where the
sphere has curvature, and has a hole where the sphere does not. Its symmetry group is a lattice where
the sphere's is a rotation group. The same constant off both shows that shape and topology do not
matter. The result is exact, and not a sample.

### cut_project.py -- reading a dimension off a line

Slice a periodic structure in `n` dimensions at an irrational angle, and project it into fewer. It
comes out quasiperiodic: never one period, but several with irrational ratios between them. Penrose
tilings are a five-dimensional lattice seen in two. Icosahedral quasicrystals are six seen in three.
The correspondence runs both ways: any quasiperiodic pattern lifts to a periodic lattice in high
enough dimension. That gives a measurement:

```
the count of rationally independent periods in a one dimensional reading
  equals the dimension of the lattice it was cut from
```

Two independent periods means a two-dimensional lattice at minimum. One means the thing was already
periodic, and nothing hid. Thus a boundary reading can report the dimension of a structure that it never
had access to. It counts how many of its periods refuse to be multiples of one another. A
square lattice cut at the golden slope gives the Fibonacci chain, checked against exact values.

### octant_lex.py -- the eight-character alphabet

Split space by the sign of each coordinate. The eight regions tile with no gap and no overlap, and on
the boundary they cut eight spherical triangles with **three** right angles each. By Girard's
theorem the area of a spherical triangle is its angle excess,

```
A = 3 pi / 2 - pi = pi / 2,      8 x pi/2 = 4 pi
```

the area of the sphere. The tiling is exact and the pieces congruent. No character is larger than
another by construction; the measured shares total `1.000000000000000`.

The alphabet is the fraction of the lit set in each octant, one word of eight numbers per state. It
is **rank 8, blind in 248 of 256 directions**, and at fixed weight the shares carry one constraint
and leave seven free numbers. Seven real numbers will separate sixty-four arbitrary states whether
the seven mean anything. Distinctness at that sample size is not evidence.

### quotient_coherence.py -- how much of a change the alphabet could see

A difference `d` between two states is visible only in the row space of the reading map. With `P` the
projection onto that row space, the visible fraction is

```
||P d||^2 / ||d||^2
```

and the definition of coherence has to be on the quotient by the null space. Otherwise it counts
invisible differences as differences.

**The baseline depends on the constraint and the two answers differ.** For unconstrained differences
it is `8/256`. For differences that keep the weight it is `7/255`. The eight octant indicators sum to
the all-ones vector, and all-ones lies in the row space. That uses one dimension of the difference
space. Verified over 20,000 draws: `0.03132` unconstrained against a predicted `8/256 =
0.03125`, and `0.02751` with the weight kept against a predicted `7/255 = 0.02745`.

### arm_draw.py -- does a reading depend on how the arm was drawn

One arm drawn several ways, read against the same lit set. A reading that changes when only the
drawing changes reports the drawing.

**Compared at three levels, and the aggregate alone is one level too few.** A character is a sum, and a
sum hides a pair of moves that cancel inside it. Two points that swap arms leave both characters
exactly where they were, while the arms are no longer the arms. So the report gives the per-point
weight, the count of points reassigned, and the character.

| redraw                         | weight    | points reassigned | character    |
| ------------------------------ | --------- | ----------------- | --------- |
| point cloud, record round trip | 0         | 0 of 256          | 0         |
| dwell on a line                | 0         | 0 of 256          | 0         |
| rotated frame, frame carried   | 2.220e-16 | 0 of 256          | 2.168e-18 |
| algebraic recombination        | no arm    | no arm            | 2.776e-17 |

**A clearance pre-check decides the rotated case before it runs.** The min over placement points of the
distance to the nearest arm face is `0.000e+00` at index 0, structurally, at each size from 64 to 4096.
Thus a crossing is available, and clearance does not establish a clean result. Under the carried
rotation, index 0 kept its arm by a dot product of `+3.123e-17`, three parts in `1e17` from the other
way. Thus the module makes the narrow claim. It is independent of its drawing for 255 points by
measurement, and for one by convention, printed as that split.

**The frame fault is smaller in the characters than it has any right to be.** State the arms in a
rotated frame, and read the object in the original one. That sends **199 of 256** points to a
different arm, and the eight characters move **3.92 percent**. Four fifths of the points relocate and the reading
barely registers it, because the move lives mostly in the 248 directions the alphabet is blind in.
That is the rank bound as a hazard that somebody could ship. It is why the report gives the point
count beside the character.

### dsp.py and exact.py -- two transforms, and why there are two

`dsp.py` is the fast path: FFT, windows and signal sources, standard library only, shared by
`build_sound_view.py` and `build_sweep_view.py`.

`exact.py` is for when float64 is the thing under measurement. A double carries 53 bits of mantissa.
That puts the arithmetic's own noise floor around 300 dB down, far below anything in a recording and
far above nothing. Sometimes the question is what the analysis invents, instead of what the signal
contains. Then the transform has to be quieter than the effect that the search looks for.

All in it is `decimal.Decimal` at a precision that the caller chooses. It computes pi, sine and cosine
there, and does not look them up. `math` has no more precision to give than the double it returns.

Cost grows steeply: a 256-point transform at 1024 bits is seconds and a 4096-point transform at the
same precision is minutes. That is the price of the floor, and it is why the fast path stays the
default.

`examples/proofing/precision_floor.py` is this module's argument applied to the boundary reading. It
reaches the same conclusion by measurement. The residual of a rotation null falls 0.9861 decades per
digit of precision, against a prediction of exactly 1.0000. A reported floor of `4.005e-16`
belongs to float64 and not to the reading.

## The gates

| tool                    | what it refuses                                                                                                                                                |
| ----------------------- | -------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `null_harness.py`       | A threshold picked by judgment. Runs a move that changes nothing and reads the residual, after proving itself against a deliberately broken null. Six floors. |
| `grid_error.py`         | The drawn picture located in for the field. Measures the mesh against exact evaluation.                                                                       |
| `script_check.py`       | A page whose script does not parse, and a page with a frame loop and no watch on it.                                                                           |
| `parity_check.py`       | The bar and the scheme judging one setting two ways, and a frame watch that does not report a throw or a loop that stops.                                      |
| `generate_template.py`  | A built page whose toolbox pieces differ from the toolbox, and a template with two data placeholders or a script left open.                                           |
| `data_check.py`         | A page whose script reads a key its own data does not carry, with no guard on the read.                                                                        |
| `inert_report.py`       | Refuses nothing. Prints which of a page's optional features came out inert, telling a reader before they open it.                                              |
| `frame_audit.py`        | An allocation on the per-frame path, and a disposal of something built once.                                                                                   |
| `gpu_pack.py`           | The device packer's answers, graded across shapes and dimensions.                                                                                              |
| `out_path.py`           | A tool writing its page beside itself.                                                                                                                         |
| `settings.py`           | An unknown `--set` key, which is otherwise silent.                                                                                                             |
| `make_shadow_figure.py` | Renders the residue shadow as a character map for the research paper.                                                                                                    |

**`grid_error.py` in one line.** An interpolation of a wave of length `lambda` over a step `h` is
wrong by about `(pi h / lambda)^2 / 2`. A degree-`l` harmonic has length `360/l` degrees.

At degree 10 on the 36 by 72 grid, the value error is 5.9 percent of the picture's contrast at worst,
and 1.1 percent typical. The **surface normal** is 7.47 degrees off at the median, and 47.15 degrees
off at the 95th percentile. Shading reads the gradient, and a linear interpolant's gradient is
constant inside a triangle. The normal is the column that shows. Half the step divides the error by
3.95, against a predicted 4.

**`null_harness.py` and what its floors are.** The power-under-rotation floor reads `4.005e-16`.
That is the correct threshold to hand a caller running in float64. It is not a property of the
boundary: the law puts that residual at exactly zero. See `precision_floor.py`.

**`inert_report.py` prints a receipt, and it fails nothing. That distinction is the design.** A room
page built with no `clock` key is not defective. A guard covers each read of that key in the
template. A clock-less room is a supported mode, and `data_check` is right to pass it. A reader needs
to know which half of the page is asleep.

This prints `this page has no clock, no sources`, and returns nothing that anybody can fail on. It
reports only absences under a guard. An absence with no guard is `data_check`'s finding, and a second
report of it would grade one page by two rules. For the same reason, it imports the guard analysis
from `data_check`.
