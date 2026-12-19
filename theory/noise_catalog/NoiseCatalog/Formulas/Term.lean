import NoiseCatalog.Formula
import NoiseCatalog.Shapes

/-!
# The terms of the lane: the mean image, the row bands, the column bands and the level of each frame

Four readers of `arto_sieve.c` take a term of one value at each pixel, line or frame, and strip it from the lane. Each
follows `arto_sieve_term_read`:

1. `noise_page_read` or `noise_depth_read` at level 0 read a rounded mean. It is the mean of each pixel over the
   frames, of each row, of each column, or of each frame.
2. `noise_term_lowest` finds the least of each sample less its term, as an exact integer.
3. Each value of the term rises by that least, cast to the lane. The least of the rest is then 0 where no sample wraps.
4. `noise_term_stripped` takes the term out of each sample, modulo 65,536. `noise_term_restored` puts it back.

The C reads the term's value at an index as `noise_term_value` does. The page holds one value per pixel of a frame.
The scalar holds one per frame, and a depth one per frame and index of its axis.

- `laneAdd_laneSub`: a sum modulo 65,536 undoes a difference modulo 65,536, for each sample of the lane.
- `termStrip_valid` and `termRestore_strip`: the obligations of `Formula` for each shape.
- `meanImage`, `rowBands`, `columnBands` and `frameLevels`: the four formulas, each with a witness by `decide`.
-/

namespace NoiseCatalog.Formulas

open NoiseCatalog Lattice

/-! ## The lane -/

/-- `(unsigned short)(v - t)`: the difference modulo 65,536. -/
def laneSub (v t : Nat) : Nat := (v + laneWords - t % laneWords) % laneWords

/-- `(unsigned short)(v + t)`: the sum modulo 65,536. -/
def laneAdd (v t : Nat) : Nat := (v + t) % laneWords

theorem laneSub_lt (v t : Nat) : laneSub v t < laneWords := Nat.mod_lt _ (by decide)

theorem laneAdd_lt (v t : Nat) : laneAdd v t < laneWords := Nat.mod_lt _ (by decide)

theorem laneAdd_laneSub (v t : Nat) (hv : v < laneWords) : laneAdd (laneSub v t) t = v := by
  unfold laneAdd laneSub laneWords at *
  omega

theorem laneSub_laneAdd (v t : Nat) (hv : v < laneWords) : laneSub (laneAdd v t) t = v := by
  unfold laneAdd laneSub laneWords at *
  omega

/-- Each sample less the value at its index, as one walk of the C writes it. -/
def subAt (L : Lattice) (value : Nat → Nat) : Lattice := L.mapIdx (fun i v => laneSub v (value i))

/-- Each sample plus the value at its index. -/
def addAt (L : Lattice) (value : Nat → Nat) : Lattice := L.mapIdx (fun i v => laneAdd v (value i))

theorem subAt_valid (L : Lattice) (value : Nat → Nat) (hv : L.Valid) : (subAt L value).Valid :=
  mapIdx_valid L _ hv (fun _ _ => laneSub_lt _ _)

theorem addAt_valid (L : Lattice) (value : Nat → Nat) (hv : L.Valid) : (addAt L value).Valid :=
  mapIdx_valid L _ hv (fun _ _ => laneAdd_lt _ _)

theorem addAt_subAt (L : Lattice) (value : Nat → Nat) (hv : L.Valid) : addAt (subAt L value) value = L := by
  refine ext_samples (addAt (subAt L value) value) L ⟨rfl, rfl, rfl⟩ (by simp [addAt, subAt, mapIdx]) ?_
  intro i ha hb
  simp only [addAt, subAt, mapIdx, List.getElem_mapIdx]
  exact laneAdd_laneSub _ _ (hv.2 _ (List.getElem_mem hb))

/-! ## The shapes of a term in the lane -/

/-- The shapes of `NoiseTerm` whose values lie in an array: a page, a depth on one axis, a scalar. -/
inductive TermShape where
  | page
  | depth (a : Axis)
  | scalar
  deriving DecidableEq, Repr

/-- `NoiseTerm` of a page, depth or scalar: its shape and its values. -/
structure LaneTerm where
  shape : TermShape
  values : List Nat
  deriving DecidableEq, Repr

/-- The index into the term's values of the sample at index `i`, as `noise_term_value` computes it. -/
def termIndex (L : Lattice) : TermShape → Nat → Nat
  | .page, i => L.row i * L.columns + L.column i
  | .scalar, i => L.frame i
  | .depth .frame, i => L.frame i
  | .depth .row, i => L.frame i * L.rows + L.row i
  | .depth .column, i => L.frame i * L.columns + L.column i

/-- The values that a term of each shape holds. -/
def termLength (L : Lattice) : TermShape → Nat
  | .page => L.rows * L.columns
  | .scalar => L.frames
  | .depth .frame => L.frames
  | .depth .row => L.frames * L.rows
  | .depth .column => L.frames * L.columns

/-- The caller's contract: one value of the lane at each index the shape names. The C cannot check a length, and so
the model refuses a term that breaks it. -/
def LaneTerm.fits (L : Lattice) (t : LaneTerm) : Bool :=
  t.values.length == termLength L t.shape && t.values.all (· < laneWords)

/-- The term's value at the sample of index `i`. -/
def LaneTerm.at (L : Lattice) (t : LaneTerm) (i : Nat) : Nat := t.values.getD (termIndex L t.shape i) 0

/-- `noise_term_stripped`. -/
def termStrip (L : Lattice) (t : LaneTerm) : Option (Lattice × LaneTerm) :=
  if t.fits L then some (subAt L (t.at L), t) else none

/-- `noise_term_restored`. -/
def termRestore (R : Lattice) (t : LaneTerm) : Option Lattice :=
  if t.fits R then some (addAt R (t.at R)) else none

theorem termStrip_valid (L : Lattice) (t : LaneTerm) (R : Lattice) (k : LaneTerm) (hv : L.Valid)
    (h : termStrip L t = some (R, k)) : R.Valid ∧ R.SameExtent L := by
  unfold termStrip at h
  split at h
  · cases h
    exact ⟨subAt_valid L _ hv, ⟨rfl, rfl, rfl⟩⟩
  · cases h

theorem termRestore_strip (L : Lattice) (t : LaneTerm) (R : Lattice) (k : LaneTerm) (hv : L.Valid)
    (h : termStrip L t = some (R, k)) : termRestore R k = some L := by
  unfold termStrip at h
  split at h
  · rename_i hf
    cases h
    have hf' : t.fits (subAt L (t.at L)) = true := hf
    simp only [termRestore, hf', ite_true]
    exact congrArg some (addAt_subAt L _ hv)
  · cases h

/-! ## The reader of `arto_sieve_term_read` -/

/-- `noise_rounded_mean`, cast to the lane as its `unsigned short` result is. -/
def roundedMean (sum count : Nat) : Nat := (sum + count / 2) / count % laneWords

/-- The sample at an index, 0 past the end. A valid lattice holds one at each place. -/
def sampleAt (L : Lattice) (i : Nat) : Nat := L.samples.getD i 0

/-- The sum of the samples at `count` indices from `base`, a stride apart. -/
def strideSum (L : Lattice) (base stride count : Nat) : Nat :=
  ((List.range count).map (fun k => sampleAt L (base + k * stride))).sum

/-- The places of a frame. -/
def plane (L : Lattice) : Nat := L.rows * L.columns

/-- `noise_page_read` at level 0: the rounded mean of each pixel over the frames. -/
def pageRead (L : Lattice) : List Nat :=
  (List.range (plane L)).map (fun p => roundedMean (strideSum L p (plane L) L.frames) L.frames)

/-- `noise_depth_read` at level 0, on the row axis: the rounded mean of each row of each frame. Index `j` is
`frame * rows + row`, and its row starts at `j * columns`. -/
def rowRead (L : Lattice) : List Nat :=
  (List.range (L.frames * L.rows)).map (fun j => roundedMean (strideSum L (j * L.columns) 1 L.columns) L.columns)

/-- `noise_depth_read` on the column axis: the rounded mean of each column of each frame. Index `j` is
`frame * columns + column`. -/
def columnRead (L : Lattice) : List Nat :=
  (List.range (L.frames * L.columns)).map (fun j =>
    roundedMean (strideSum L (j / L.columns * plane L + j % L.columns) L.columns L.rows) L.rows)

/-- `noise_depth_read` on the frame axis: the rounded mean of each frame. -/
def frameRead (L : Lattice) : List Nat :=
  (List.range L.frames).map (fun f => roundedMean (strideSum L (f * plane L) 1 (plane L)) (plane L))

/-- The values that each shape's reader gives. -/
def shapeRead (L : Lattice) : TermShape → List Nat
  | .page => pageRead L
  | .scalar => frameRead L
  | .depth .frame => frameRead L
  | .depth .row => rowRead L
  | .depth .column => columnRead L

/-- `noise_term_lowest`: the least of each sample less its term, from a start of 65,535. -/
def lowest (L : Lattice) (t : LaneTerm) : Int :=
  ((List.range L.size).map (fun i => (sampleAt L i : Int) - (t.at L i : Int))).foldl min 65535

/-- `(unsigned short)lowest`: the least, modulo 65,536. -/
def laneOf (z : Int) : Nat := (z % (laneWords : Int)).toNat

/-- The C's empty field: no samples, or a count of 0. -/
def empty (L : Lattice) : Bool := L.frames == 0 || L.rows == 0 || L.columns == 0

/-- `arto_sieve_term_read`: the read, then each value raised by the least of the rest. -/
def termRead (shape : TermShape) (L : Lattice) : Option LaneTerm :=
  if empty L then none
  else
    let t : LaneTerm := ⟨shape, shapeRead L shape⟩
    let c := laneOf (lowest L t)
    some ⟨shape, t.values.map (fun v => laneAdd v c)⟩

/-- Each reader gives one value for each index that its shape names. -/
theorem shapeRead_length (L : Lattice) (s : TermShape) : (shapeRead L s).length = termLength L s := by
  cases s with
  | page => simp [shapeRead, pageRead, termLength, plane]
  | scalar => simp [shapeRead, frameRead, termLength]
  | depth a => cases a <;> simp [shapeRead, frameRead, rowRead, columnRead, termLength]

/-- The strip takes each term that `termRead` reads: its length is the shape's, and each value lies in the lane. -/
theorem termRead_strips (shape : TermShape) (L : Lattice) (t : LaneTerm) (h : termRead shape L = some t) :
    ∃ R k, termStrip L t = some (R, k) := by
  unfold termRead at h
  split at h
  · cases h
  · cases h
    have hf : LaneTerm.fits L ⟨shape, (shapeRead L shape).map (fun v => laneAdd v (laneOf (lowest L
        ⟨shape, shapeRead L shape⟩)))⟩ = true := by
      simp only [LaneTerm.fits, List.length_map, shapeRead_length, beq_self_eq_true, Bool.true_and,
        List.all_eq_true, List.mem_map]
      intro v ⟨w, _, hw⟩
      rw [← hw]
      exact decide_eq_true (laneAdd_lt _ _)
    exact ⟨_, _, by simp only [termStrip, hf, ite_true]; rfl⟩

/-! ## The four formulas -/

/-- The formula of a term reader of shape `shape`, with a witness that the caller checks by `decide`. -/
def termFormula (name : String) (places : List Nat) (shapes : List Shape) (shape : TermShape) (w : Lattice)
    (hw : w.Valid)
    (ht : takes (termRead shape) termStrip w = true) : Formula where
  name := name
  places := places
  kind := .additive
  shapes := shapes
  Term := LaneTerm
  read := termRead shape
  strip := termStrip
  restore := termRestore
  strip_valid := termStrip_valid
  restore_strip := termRestore_strip
  read_strips := fun L t _ h => termRead_strips shape L t h
  witness := w
  witness_valid := hw
  witness_takes := ht

/-- Two frames of one row of two pixels. The pixels hold 11 and 21 on the mean, and the frames differ by 2. -/
def twoFrames : Lattice := ⟨2, 1, 2, [10, 20, 12, 22]⟩

/-- One frame of two rows of two pixels, with rows apart and columns apart. -/
def bands : Lattice := ⟨1, 2, 2, [3, 5, 9, 11]⟩

/-- "the mean image": rows 1, 17, 23 and 24 of the C catalog. -/
def meanImage : Formula :=
  termFormula "the mean image" [1, 17, 23, 24] [.page] .page twoFrames (by decide) (by decide)

/-- "the row bands": row 7. -/
def rowBands : Formula :=
  termFormula "the row bands" [7] [.depth] (.depth .row) bands (by decide) (by decide)

/-- "the column bands": row 8. -/
def columnBands : Formula :=
  termFormula "the column bands" [8] [.depth] (.depth .column) bands (by decide) (by decide)

/-- "the level of each frame": rows 26, 33 and 36. -/
def frameLevels : Formula :=
  termFormula "the level of each frame" [26, 33, 36] [.scalar, .depth] .scalar twoFrames (by decide) (by decide)

/-! ## The rows the C gives -/

/-- The mean image of `twoFrames` is 11 and 21. The least rest is -1, and so the term is 10 and 20, and the rest is
0, 0, 2 and 2. -/
example : termRead .page twoFrames = some ⟨.page, [10, 20]⟩ ∧
    termStrip twoFrames ⟨.page, [10, 20]⟩ = some (⟨2, 1, 2, [0, 0, 2, 2]⟩, ⟨.page, [10, 20]⟩) := by
  decide

/-- The row bands of `bands` are 4 and 10, and the least rest is -1. -/
example : termRead (.depth .row) bands = some ⟨.depth .row, [3, 9]⟩ := by decide

/-- The column bands of `bands` are 6 and 8, and the least rest is -3. -/
example : termRead (.depth .column) bands = some ⟨.depth .column, [3, 5]⟩ := by decide

/-- A term that wraps: the strip of 5 from 2 gives 65,533, and the restore gives 2 back. -/
example : termStrip ⟨1, 1, 1, [2]⟩ ⟨.scalar, [5]⟩ = some (⟨1, 1, 1, [65533]⟩, ⟨.scalar, [5]⟩) ∧
    termRestore ⟨1, 1, 1, [65533]⟩ ⟨.scalar, [5]⟩ = some ⟨1, 1, 1, [2]⟩ := by
  decide

/-- The strip refuses a term of the wrong length. -/
example : termStrip twoFrames ⟨.page, [1]⟩ = none := by decide

end NoiseCatalog.Formulas
