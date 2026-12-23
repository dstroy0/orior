/-!
# The catalog of noise categories, the set N*

Each category of noise in a set is one row of this catalog. A row names five things:

- its law: how one draw of it comes about;
- its support: the samples that one draw reaches;
- its memory: how a draw at one frame ties to a draw at another;
- its reading: the exact sums that measure it;
- its strip: how the strip can take it out of a frame, if at all.

The rows 1 to 30 are the rows of the engine workbook's noise vector integration table. The rows after 30 come from
the literature on sensors, clocks and images of medicine:

- random telegraph noise in a pixel's source follower: a pixel that jumps between two or more levels;
- impulses such as the hits of cosmic rays (van Dokkum 2001, L.A.Cosmic): sparse, sharp, one frame;
- the power laws of frequency noise, S(f) as a sum of h_α f^α. They are white, flicker and random walk. The
  Allan variance reads them over spans of powers of two;
- speckle: a scale on the signal with an exponential law, in coherent images;
- Rician noise: the magnitude of a complex Gaussian pair, in MRI;
- periodic interference, such as the line frequency of the mains;
- the 1/f bands of each output of a detector;
- the noise of the column parity (ACN). The even and the odd columns of an output each carry a 1/f draw of their own
  (Rauscher 2015, arXiv 1509.06264);
- the reset of a pixel over the reads of one integration. The reads share one draw, and an image takes it out;
- persistence: traps hold charge from a bright frame and release it later. The release follows a power law of slope -1
  (the WFC3 handbook) or a sum of exponentials (Tulloch 2019, arXiv 1908.06469);
- the charge transfer trail: traps hold charge from a bright pixel, and the pixels after it receive it (Massey 2010,
  arXiv 0909.0507);
- the brighter-fatter effect: the charge of a pixel pushes later charge to its neighbors, and the covariance grows with
  the flux (Astier 2019, arXiv 1905.08677);
- the uneven steps of a converter, its differential nonlinearity. The census of the codes shows them.

A category of strip `additive` comes out of each frame by `strip`, and `restore_strip` gives it back. A category of
strip `scale` comes out only through a table of the lane's alphabet (C21), where that table is a bijection. A
category of strip `sparse` comes out as its places and its values, a two-part code (C2). A category of strip `drawn`
is irreducible. Its draws are the floor, and only its law prices the coder (F5). Ω is the last row. It holds what
the other rows leave.

- `rows_once`: each row number from 1 to 30 belongs to one category.
- `count`: the catalog holds 45 categories.
- `drawn_has_reading`: each drawn category names a reading of its law.
- `fixed_strips`: each category of fixed memory strips. A drawn category has no fixed memory.
- `omega_last`: Ω is the only open category, and the catalog ends with it.
- `shape_iff_drawn`: a category has a term of some shape exactly where its strip is not `drawn`.
- `shot_drawn`: photon shot heads the catalog with the strip `drawn`. The slope of the transfer line reads it.
- `names_length`: each category has one name.
-/

namespace NoiseCatalog

/-- How one draw of a category comes about. -/
inductive Law where
  /-- a count of independent events: Poisson, then a gain -/
  | count
  /-- a sum of many small level-free draws: read, thermal, reset -/
  | additive
  /-- a uniform draw over one step of the lane -/
  | uniform
  /-- a value fixed by the place, the same in each frame -/
  | fixed
  /-- a factor on the signal -/
  | scale
  /-- a jump among a few levels -/
  | levels
  /-- rare large events -/
  | sparse
  /-- an exponential factor on the signal (speckle) -/
  | exponential
  /-- the magnitude of a pair of draws (Rician) -/
  | magnitude
  /-- a sum of sines at fixed frequencies -/
  | periodic
  /-- a share of a signal that came before it -/
  | echo
  /-- what no other law names -/
  | open
  deriving DecidableEq, Repr

/-- The samples that one draw reaches. -/
inductive Support where
  | voxel
  | row
  | column
  | plane
  | volume
  | neighbors
  | events
  deriving DecidableEq, Repr

/-- How a draw at one frame ties to a draw at another. -/
inductive Memory where
  /-- a new draw each frame, with no tie: white -/
  | white
  /-- the same value in each frame -/
  | fixed
  /-- a power law in frequency, read on the dyadic lags -/
  | powerLaw
  /-- a dwell in one level for some frames, then a jump -/
  | dwell
  /-- a phase that runs on with the frames -/
  | phase
  /-- a share of an earlier frame that falls with the lag -/
  | decay
  deriving DecidableEq, Repr

/-- The exact sums that measure a category. -/
inductive Reading where
  /-- the slope of E[(d - d_x)²] / 4 against the level (C7, C15) -/
  | transferSlope
  /-- the intercept of the same line (C7, C14) -/
  | transferIntercept
  /-- D(k) at the lags 1, 2, 4 and on (C17) -/
  | structureFunction
  /-- the squared sums of the lines less their squares (C18) -/
  | lineSums
  /-- the products of a voxel's draw with its neighbor's (C20) -/
  | neighborProducts
  /-- the covariance of the two halves of the frames at a pixel -/
  | pixelHalves
  /-- the count of each value of the lane (12 σ² = 1 for one step) -/
  | valueCensus
  /-- the counts at 0 and at the top of the lane -/
  | clipCensus
  /-- the cumulants κ₂, κ₃, κ₄ against the level (C15, C19) -/
  | cumulants
  /-- the counts of a pixel's dwell in each level -/
  | dwellCounts
  /-- a clipped Laplacian over the noise model, per frame -/
  | laplacian
  /-- the sums of the frame against a sine and a cosine of one period -/
  | phaseSums
  /-- the second moment against the square of the first, per level -/
  | momentRatio
  /-- the samples after a bright one less the samples before it, per distance -/
  | echoSums
  /-- a calibrated source, outside the frames -/
  | calibration
  /-- no reading yet -/
  | none
  deriving DecidableEq, Repr

/-- How the strip takes a category out of a frame. -/
inductive Strip where
  /-- a term subtracted from each sample, and added back on decode -/
  | additive
  /-- a table on the lane's alphabet, a bijection (C21) -/
  | scale
  /-- the places and the values of each event, a two-part code (C2) -/
  | sparse
  /-- no strip: the draws are the floor -/
  | drawn
  deriving DecidableEq, Repr

/-- The shape of the term of a category (Shapes.lean). A drawn category has no term. -/
inductive Shape where
  | page
  | depth
  | coordinate
  | scalar
  | none
  deriving DecidableEq, Repr

/-- One row of the catalog. `row` is the row of the noise vector integration table, or 0 for a row beyond it. -/
structure Category where
  row : Nat
  law : Law
  support : Support
  memory : Memory
  reading : Reading
  strip : Strip
  shape : Shape
  deriving DecidableEq, Repr

open Law Support Memory Reading Strip Shape in
/-- The catalog, the set N*. Ω is last. -/
def catalog : List Category :=
  [ ⟨1, .count, .voxel, .white, .transferSlope, .drawn, .none⟩,
    ⟨2, .fixed, .voxel, .fixed, .calibration, .additive, .page⟩,
    ⟨3, .count, .voxel, .white, .calibration, .drawn, .none⟩,
    ⟨4, .additive, .voxel, .white, .transferIntercept, .drawn, .none⟩,
    ⟨5, .additive, .voxel, .white, .transferIntercept, .drawn, .none⟩,
    ⟨6, .additive, .voxel, .white, .transferIntercept, .drawn, .none⟩,
    ⟨7, .additive, .voxel, .powerLaw, .structureFunction, .drawn, .none⟩,
    ⟨8, .additive, .row, .white, .lineSums, .additive, .depth⟩,
    ⟨9, .additive, .column, .white, .lineSums, .additive, .depth⟩,
    ⟨10, .scale, .volume, .powerLaw, .lineSums, .scale, .scalar⟩,
    ⟨11, .sparse, .events, .white, .cumulants, .sparse, .coordinate⟩,
    ⟨12, .scale, .voxel, .white, .cumulants, .drawn, .none⟩,
    ⟨13, .count, .voxel, .white, .calibration, .drawn, .none⟩,
    ⟨14, .scale, .volume, .fixed, .calibration, .scale, .scalar⟩,
    ⟨15, .scale, .volume, .fixed, .transferSlope, .scale, .scalar⟩,
    ⟨16, .fixed, .neighbors, .fixed, .calibration, .scale, .page⟩,
    ⟨17, .additive, .neighbors, .white, .neighborProducts, .drawn, .none⟩,
    ⟨18, .fixed, .voxel, .fixed, .pixelHalves, .additive, .page⟩,
    ⟨19, .scale, .voxel, .fixed, .pixelHalves, .scale, .page⟩,
    ⟨20, .fixed, .voxel, .fixed, .pixelHalves, .sparse, .coordinate⟩,
    ⟨21, .fixed, .voxel, .fixed, .pixelHalves, .sparse, .coordinate⟩,
    ⟨22, .uniform, .voxel, .white, .valueCensus, .drawn, .none⟩,
    ⟨23, .fixed, .voxel, .fixed, .clipCensus, .sparse, .coordinate⟩,
    ⟨24, .fixed, .voxel, .fixed, .valueCensus, .additive, .page⟩,
    ⟨25, .additive, .plane, .fixed, .neighborProducts, .additive, .page⟩,
    ⟨26, .scale, .volume, .fixed, .transferSlope, .scale, .scalar⟩,
    ⟨27, .additive, .volume, .white, .valueCensus, .additive, .scalar⟩,
    ⟨28, .sparse, .events, .white, .none, .sparse, .coordinate⟩,
    ⟨29, .additive, .neighbors, .white, .neighborProducts, .drawn, .none⟩,
    ⟨30, .open, .volume, .white, .none, .drawn, .none⟩,
    ⟨0, .levels, .voxel, .dwell, .dwellCounts, .sparse, .coordinate⟩,
    ⟨0, .sparse, .events, .white, .laplacian, .sparse, .coordinate⟩,
    ⟨0, .additive, .voxel, .white, .structureFunction, .drawn, .none⟩,
    ⟨0, .additive, .volume, .powerLaw, .structureFunction, .additive, .depth⟩,
    ⟨0, .exponential, .voxel, .white, .momentRatio, .drawn, .none⟩,
    ⟨0, .magnitude, .voxel, .white, .momentRatio, .drawn, .none⟩,
    ⟨0, .periodic, .volume, .phase, .phaseSums, .additive, .scalar⟩,
    ⟨0, .additive, .row, .powerLaw, .lineSums, .additive, .depth⟩,
    ⟨0, .additive, .row, .powerLaw, .lineSums, .additive, .depth⟩,
    ⟨0, .additive, .voxel, .dwell, .pixelHalves, .additive, .page⟩,
    ⟨0, .echo, .voxel, .decay, .echoSums, .additive, .scalar⟩,
    ⟨0, .echo, .column, .white, .echoSums, .additive, .scalar⟩,
    ⟨0, .count, .neighbors, .white, .neighborProducts, .drawn, .none⟩,
    ⟨0, .uniform, .voxel, .white, .valueCensus, .drawn, .none⟩,
    ⟨0, .open, .volume, .white, .none, .drawn, .none⟩ ]

/-- The name of each category, in the order of the catalog. -/
def names : List String :=
  [ "photon shot",
    "dark current level",
    "dark current shot",
    "read",
    "thermal, Johnson-Nyquist",
    "reset, kTC",
    "1/f flicker",
    "row banding",
    "column banding",
    "shared light scale",
    "clock-induced charge",
    "multiplicative excess F",
    "partition",
    "quantum efficiency",
    "gain",
    "optical crosstalk",
    "electrical crosstalk",
    "fixed pattern, DSNU",
    "PRNU",
    "hot pixels",
    "dust",
    "quantization",
    "clipping",
    "constant region",
    "dim z correlation",
    "bending transfer curve",
    "sample-wide entropy bump",
    "mitosis or lysis bump",
    "fluidic covariance",
    "Ω row of the table",
    "random telegraph noise",
    "impulses, cosmic rays",
    "white frequency noise, α = 0",
    "random walk drift, α = -2",
    "speckle",
    "Rician",
    "periodic interference",
    "output banding, 1/f",
    "alternating column noise",
    "reset over an integration",
    "persistence",
    "charge transfer trail",
    "brighter-fatter",
    "uneven converter steps, DNL",
    "Ω, the open term" ]

theorem names_length : names.length = catalog.length := by decide

theorem count : catalog.length = 45 := by decide

/-- Each row of the integration table, 1 to 30, belongs to exactly one category. -/
theorem rows_once : ∀ r ∈ List.range' 1 30, (catalog.filter (fun c => c.row == r)).length = 1 := by decide

/-- Each drawn category names a reading of its law, except the open ones. -/
theorem drawn_has_reading :
    ∀ c ∈ catalog, c.strip = .drawn → c.law ≠ .open → c.reading ≠ .none := by decide

/-- A category with fixed memory is the same in each frame, and the catalog strips each one. -/
theorem fixed_strips : ∀ c ∈ catalog, c.memory = .fixed → c.strip ≠ .drawn := by decide

/-- The catalog ends with Ω, and the open law has the drawn strip in each of its rows. -/
theorem omega_last :
    catalog.getLast? = some ⟨0, .open, .volume, .white, .none, .drawn, .none⟩ ∧
      ∀ c ∈ catalog, c.law = .open → c.strip = .drawn := by decide

/-- A category has a term exactly where it strips: the shape none and the strip drawn go together. -/
theorem shape_iff_drawn : ∀ c ∈ catalog, c.shape = .none ↔ c.strip = .drawn := by decide

/-- Photon shot has the strip `drawn`. Its draws are the floor, and the slope of the transfer line reads them. -/
theorem shot_drawn : catalog.head? = some ⟨1, .count, .voxel, .white, .transferSlope, .drawn, .none⟩ := by decide

end NoiseCatalog
