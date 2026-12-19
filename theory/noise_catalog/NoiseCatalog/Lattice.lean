import NoiseCatalog.Scales

/-!
# The lattice as the C holds it

`NoiseField` of `noise_catalog.h` holds a count of frames, rows and columns, and one array of 16-bit samples. The
samples lie frame by frame, each frame row by row. The sample at frame `t`, row `y` and column `x` lies at index
`(t * rows + y) * columns + x`.

A lattice here is that record: the three counts and the samples as a list. A lattice is valid where the list holds one
sample for each place, and each sample is a word of the lane. Each formula of the catalog maps a valid lattice to a
valid lattice of the same extent.

- `index_place`: the frame, row and column of an index name it back.
- `place_lt`: an index below the size has its row and its column below their counts.
- `site_place_lt`: the site of an index in a mosaic of side `s` lies below `s * s`.
- `mapIdx_valid`: a map of each sample that stays in the lane keeps the lattice valid.
-/

namespace NoiseCatalog

/-- The words of the lane: a sample of `unsigned short`. -/
def laneWords : Nat := 65536

/-- The lattice of `NoiseField`: the counts and the samples in the order of the C's array. -/
structure Lattice where
  frames : Nat
  rows : Nat
  columns : Nat
  samples : List Nat
  deriving DecidableEq, Repr

namespace Lattice

/-- The places of the lattice: frames times rows times columns. -/
def size (L : Lattice) : Nat := L.frames * L.rows * L.columns

/-- A lattice that the C can hold: one sample at each place, each a word of the lane. -/
def Valid (L : Lattice) : Prop := L.samples.length = L.size ∧ ∀ v ∈ L.samples, v < laneWords

instance (L : Lattice) : Decidable L.Valid := by
  unfold Valid
  exact inferInstance

/-- Two lattices of one extent. -/
def SameExtent (a b : Lattice) : Prop := a.frames = b.frames ∧ a.rows = b.rows ∧ a.columns = b.columns

/-- The column of an index: its remainder by the columns. -/
def column (L : Lattice) (i : Nat) : Nat := i % L.columns

/-- The row of an index: its quotient by the columns, then the remainder by the rows. -/
def row (L : Lattice) (i : Nat) : Nat := i / L.columns % L.rows

/-- The frame of an index: its quotient by a frame's places. -/
def frame (L : Lattice) (i : Nat) : Nat := i / L.columns / L.rows

/-- The index of the place at frame `t`, row `y` and column `x`, as the C's walks compute it. -/
def indexOf (L : Lattice) (t y x : Nat) : Nat := (t * L.rows + y) * L.columns + x

/-- The site of an index in a mosaic of side `s`, as `noise_site_walk` visits it. -/
def site (L : Lattice) (s i : Nat) : Nat := siteOf s (L.row i) (L.column i)

/-- Each sample mapped by its index: the result of a walk of the C that writes each place once. -/
def mapIdx (L : Lattice) (f : Nat → Nat → Nat) : Lattice := { L with samples := L.samples.mapIdx f }

theorem mapIdx_extent (L : Lattice) (f : Nat → Nat → Nat) : (L.mapIdx f).SameExtent L :=
  ⟨rfl, rfl, rfl⟩

theorem mapIdx_length (L : Lattice) (f : Nat → Nat → Nat) : (L.mapIdx f).samples.length = L.samples.length := by
  simp [mapIdx]

theorem mapIdx_getElem (L : Lattice) (f : Nat → Nat → Nat) (i : Nat) (h : i < (L.mapIdx f).samples.length) :
    (L.mapIdx f).samples[i] = f i (L.samples[i]'(by simpa [mapIdx] using h)) := by
  simp [mapIdx]

/-- A map that keeps each sample of a valid lattice in the lane keeps the lattice valid. -/
theorem mapIdx_valid (L : Lattice) (f : Nat → Nat → Nat) (hv : L.Valid)
    (hf : ∀ i (h : i < L.samples.length), f i L.samples[i] < laneWords) : (L.mapIdx f).Valid := by
  refine ⟨by simp [mapIdx, size, hv.1], ?_⟩
  intro v hmem
  obtain ⟨i, hi, rfl⟩ := List.getElem_of_mem hmem
  rw [mapIdx_getElem]
  exact hf i (by simpa [mapIdx] using hi)

/-- A test of each sample with its index, as a check pass of the C walks them before a write pass moves one. -/
def allIdx (L : Lattice) (p : Nat → Nat → Bool) : Bool :=
  (List.range L.samples.length).all (fun i => p i (L.samples.getD i 0))

theorem allIdx_get (L : Lattice) (p : Nat → Nat → Bool) (h : L.allIdx p = true) (i : Nat)
    (hi : i < L.samples.length) : p i L.samples[i] = true := by
  unfold allIdx at h
  rw [List.all_eq_true] at h
  have := h i (List.mem_range.mpr hi)
  simpa [hi] using this

theorem allIdx_of (L : Lattice) (p : Nat → Nat → Bool)
    (h : ∀ i (hi : i < L.samples.length), p i L.samples[i] = true) : L.allIdx p = true := by
  unfold allIdx
  rw [List.all_eq_true]
  intro i hi
  have hi' := List.mem_range.mp hi
  simpa [hi'] using h i hi'

/-- Two lattices of one extent and one sample at each index are one lattice. -/
theorem ext_samples (a b : Lattice) (he : a.SameExtent b) (hl : a.samples.length = b.samples.length)
    (hs : ∀ i (ha : i < a.samples.length) (hb : i < b.samples.length), a.samples[i] = b.samples[i]) : a = b := by
  obtain ⟨hf, hr, hc⟩ := he
  cases a
  cases b
  simp only at hf hr hc
  subst hf hr hc
  simp only [mk.injEq, true_and]
  exact List.ext_getElem hl hs

/-- The frame, the row and the column of an index name it back, for every index and every count. -/
theorem index_place (L : Lattice) (i : Nat) : L.indexOf (L.frame i) (L.row i) (L.column i) = i := by
  unfold indexOf frame row column
  have h1 := Nat.div_add_mod (i / L.columns) L.rows
  have h2 := Nat.div_add_mod i L.columns
  rw [Nat.mul_comm (i / L.columns / L.rows) L.rows, h1, Nat.mul_comm (i / L.columns) L.columns, h2]

/-- An index's row and column lie below their counts. -/
theorem place_lt (L : Lattice) (i : Nat) (hr : 0 < L.rows) (hc : 0 < L.columns) :
    L.row i < L.rows ∧ L.column i < L.columns :=
  ⟨Nat.mod_lt _ hr, Nat.mod_lt _ hc⟩

/-- The site of an index lies below `s * s`. -/
theorem site_place_lt (L : Lattice) (s i : Nat) (hs : 0 < s) : L.site s i < s * s :=
  site_lt s (L.row i) (L.column i) hs

end Lattice

end NoiseCatalog
