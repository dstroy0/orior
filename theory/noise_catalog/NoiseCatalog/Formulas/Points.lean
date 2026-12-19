import NoiseCatalog.Formulas.Scales

/-!
# The coordinate terms: the clipped samples and the impulses

Two readers of `arto_sieve.c` take a list of points: "the clipped samples" and "the impulses". Each follows
`noise_points.c`. A point holds a frame, a row, a column and a value. Its value is the sample less the prediction of
its row neighbors, cast to the lane. The strip of `noise_term_applied` takes each point's value from its sample, and
the sample then holds the prediction.

- `noise_clips_read` marks each sample at 0 or at the top of the element: 255 for a parent of one byte, 65,535 for
  one of two.
- `noise_impulses_read` marks each sample whose departure from its prediction lies above Tukey's far-out fence,
  `Q3 + 3 (Q3 - Q1)`. The quartiles are exact ranks of the census of the departures.
- arto offers nothing where the reader marks no sample, or where its marks pass one in 16 of the samples.

The theorems:

- `pointRestore_strip`: the restore of the strip gives the field back, for every list of points that fits the field.
- `foldl_laneSub`: the C's walk takes each point's value from its sample in turn. At one sample, the turns give the
  sample less the sum of the values there, modulo 65,536. The model's strip is that sum.
- `quartiles_ordered`: the first quartile lies at or below the third. So `third - first` in `unsigned long long` never
  wraps, and the model's subtraction in the naturals is the C's.
- `pointsOf_ascending`: the addresses of a reader's points rise strictly, one point at each address at most.
- `gaps_restore` and `priced_restore`: arto prices each point as the gap from the address before it, cut into three
  words of 16 bits. The gaps give the addresses back, and the three words give each gap back where the field holds
  under 2^48 samples. So the price is the price of the points themselves.
-/

namespace NoiseCatalog.Formulas

open NoiseCatalog Lattice

/-! ## The points and their strip -/

/-- `NoisePoint`: a frame, a row, a column and a value. -/
structure CPoint where
  frame : Nat
  row : Nat
  column : Nat
  value : Nat
  deriving DecidableEq, Repr

/-- The address of a point: its index in the field. -/
def CPoint.address (L : Lattice) (p : CPoint) : Nat := L.indexOf p.frame p.row p.column

/-- `noise_term_fits` of a coordinate term: each point lies in the field. Its value is an `unsigned short`. -/
def pointsFit (L : Lattice) (ps : List CPoint) : Bool :=
  ps.all (fun p => p.frame < L.frames && p.row < L.rows && p.column < L.columns && p.value < laneWords)

/-- The sum of the values of the points at index `i`. -/
def pointSum (L : Lattice) (ps : List CPoint) (i : Nat) : Nat :=
  ((ps.filter (fun p => p.address L == i)).map (·.value)).sum

/-- `noise_term_stripped` of a coordinate term. -/
def pointStrip (L : Lattice) (ps : List CPoint) : Option (Lattice × List CPoint) :=
  if pointsFit L ps then some (subAt L (pointSum L ps), ps) else none

/-- `noise_term_restored` of a coordinate term. -/
def pointRestore (R : Lattice) (ps : List CPoint) : Option Lattice :=
  if pointsFit R ps then some (addAt R (pointSum R ps)) else none

theorem pointStrip_valid (L : Lattice) (ps : List CPoint) (R : Lattice) (k : List CPoint) (hv : L.Valid)
    (h : pointStrip L ps = some (R, k)) : R.Valid ∧ R.SameExtent L := by
  unfold pointStrip at h
  split at h
  · cases h
    exact ⟨subAt_valid L _ hv, ⟨rfl, rfl, rfl⟩⟩
  · cases h

theorem pointRestore_strip (L : Lattice) (ps : List CPoint) (R : Lattice) (k : List CPoint) (hv : L.Valid)
    (h : pointStrip L ps = some (R, k)) : pointRestore R k = some L := by
  unfold pointStrip at h
  split at h
  · rename_i hf
    cases h
    have hf' : pointsFit (subAt L (pointSum L ps)) ps = true := hf
    simp only [pointRestore, hf', ↓reduceIte]
    exact congrArg some (addAt_subAt L _ hv)
  · cases h

/-! ## The C's walk, one point at a time -/

theorem laneSub_laneSub (s a b : Nat) (hs : s < laneWords) : laneSub (laneSub s a) b = laneSub s (a + b) := by
  unfold laneSub laneWords at *
  omega

theorem laneAdd_laneAdd (s a b : Nat) : laneAdd (laneAdd s a) b = laneAdd s (a + b) := by
  unfold laneAdd laneWords
  omega

/-- The turns of the walk at one sample: each value taken in turn gives the sample less their sum. -/
theorem foldl_laneSub (vals : List Nat) (s : Nat) (hs : s < laneWords) :
    vals.foldl laneSub s = laneSub s vals.sum := by
  induction vals generalizing s with
  | nil =>
    unfold laneSub laneWords at *
    simp only [List.foldl_nil, List.sum_nil]
    omega
  | cons v vs ih =>
    simp only [List.foldl_cons, List.sum_cons]
    rw [ih _ (laneSub_lt _ _), laneSub_laneSub _ _ _ hs]

/-- The turns of the restore at one sample give the sample plus their sum. -/
theorem foldl_laneAdd (vals : List Nat) (s : Nat) (hs : s < laneWords) :
    vals.foldl laneAdd s = laneAdd s vals.sum := by
  induction vals generalizing s with
  | nil =>
    unfold laneAdd laneWords at *
    simp only [List.foldl_nil, List.sum_nil]
    omega
  | cons v vs ih =>
    simp only [List.foldl_cons, List.sum_cons]
    rw [ih _ (laneAdd_lt _ _), laneAdd_laneAdd]

/-! ## The prediction of the row -/

/-- The sample `j` of the row of index `i`. The row starts at `(frame * rows + row) * columns`, which is
`i / columns * columns`. -/
def lineAt (L : Lattice) (i j : Nat) : Nat := sampleAt L (i / L.columns * L.columns + j)

/-- The distance of two samples, in `unsigned int` as the C takes it. -/
def absDiff (a b : Nat) : Nat := if a ≥ b then a - b else b - a

/-- `noise_row_prediction`: the nearer row neighbor, the left one on a tie. An end takes the neighbor on its side,
and a row of one column takes the sample itself. -/
def prediction (L : Lattice) (i : Nat) : Nat :=
  let c := L.column i
  if L.columns = 1 then lineAt L i 0
  else if c = 0 then lineAt L i 1
  else if c = L.columns - 1 then lineAt L i (c - 1)
  else
    let s := lineAt L i c
    let l := lineAt L i (c - 1)
    let r := lineAt L i (c + 1)
    if absDiff s r < absDiff s l then r else l

/-- `noise_departure`: the distance of the sample from its prediction. -/
def departure (L : Lattice) (i : Nat) : Nat := absDiff (sampleAt L i) (prediction L i)

/-- The point at index `i`: its place, and the sample less the prediction, cast to the lane. -/
def pointAt (L : Lattice) (i : Nat) : CPoint :=
  ⟨L.frame i, L.row i, L.column i, laneSub (sampleAt L i) (prediction L i)⟩

/-- The points of the marked samples, in the order of the C's walk over frames, rows and columns. -/
def pointsOf (L : Lattice) (marked : Nat → Bool) : List CPoint :=
  (List.range L.size).filterMap (fun i => if marked i then some (pointAt L i) else none)

/-- `run->room`: one point for each 16 samples, and one more. -/
def room (L : Lattice) : Nat := L.size / 16 + 1

/-- arto's offer: nothing where the reader marks no sample, or where its marks pass the room. -/
def offered (L : Lattice) (ps : List CPoint) : Option (List CPoint) :=
  if ps.length = 0 || ps.length > room L then none else some ps

/-! ## The two readers -/

/-- `noise_clips_read` with arto's top, and arto's offer. -/
def clipsRead (top : Nat) (L : Lattice) : Option (List CPoint) :=
  if empty L then none else offered L (pointsOf L (fun i => sampleAt L i == 0 || sampleAt L i == top))

/-- The count of the departures at or below a magnitude. -/
def countLe (ds : List Nat) (m : Nat) : Nat := (ds.filter (· ≤ m)).length

/-- `noise_census_rank` from magnitude `m`, with `fuel` magnitudes left before 65,535. -/
def censusFrom (ds : List Nat) (r m : Nat) : Nat → Nat
  | 0 => 65535
  | fuel + 1 => if countLe ds m ≥ r then m else censusFrom ds r (m + 1) fuel

/-- `noise_census_rank`: the least magnitude whose running count reaches the rank, or 65,535. -/
def censusRank (ds : List Nat) (r : Nat) : Nat := censusFrom ds r 0 65535

/-- The first quartile's rank, `n / 4` rounded up. -/
def firstRank (n : Nat) : Nat := (n + 3) / 4

/-- The third quartile's rank, `3 n / 4` rounded up. -/
def thirdRank (n : Nat) : Nat := (3 * n + 3) / 4

/-- Tukey's far-out fence over the departures of the field. -/
def fence (L : Lattice) : Nat :=
  let ds := (List.range L.size).map (departure L)
  let first := censusRank ds (firstRank L.size)
  let third := censusRank ds (thirdRank L.size)
  third + 3 * (third - first)

/-- `noise_impulses_read` and arto's offer. -/
def impulsesRead (L : Lattice) : Option (List CPoint) :=
  if empty L then none else offered L (pointsOf L (fun i => departure L i > fence L))

/-! ## The quartiles lie in order -/

theorem censusFrom_ge (ds : List Nat) (r m fuel : Nat) (h : m + fuel ≤ 65535) : m ≤ censusFrom ds r m fuel := by
  induction fuel generalizing m with
  | zero => simp only [censusFrom]; omega
  | succ f ih =>
    simp only [censusFrom]
    split
    · exact Nat.le_refl m
    · exact Nat.le_trans (Nat.le_succ m) (ih (m + 1) (by omega))

theorem censusFrom_mono (ds : List Nat) (r1 r2 m fuel : Nat) (hr : r1 ≤ r2) (h : m + fuel ≤ 65535) :
    censusFrom ds r1 m fuel ≤ censusFrom ds r2 m fuel := by
  induction fuel generalizing m with
  | zero => simp [censusFrom]
  | succ f ih =>
    simp only [censusFrom]
    by_cases h2 : countLe ds m ≥ r2
    · have h1 : countLe ds m ≥ r1 := Nat.le_trans hr h2
      simp only [h1, h2, ↓reduceIte, Nat.le_refl]
    · simp only [h2, ↓reduceIte]
      by_cases h1 : countLe ds m ≥ r1
      · simp only [h1, ↓reduceIte]
        exact Nat.le_trans (Nat.le_succ m) (censusFrom_ge ds r2 (m + 1) f (by omega))
      · simp only [h1, ↓reduceIte]
        exact ih (m + 1) (by omega)

theorem ranks_ordered (n : Nat) : firstRank n ≤ thirdRank n := by
  unfold firstRank thirdRank
  omega

/-- The first quartile lies at or below the third, and so `third - first` never wraps in the C. -/
theorem quartiles_ordered (ds : List Nat) (n : Nat) : censusRank ds (firstRank n) ≤ censusRank ds (thirdRank n) :=
  censusFrom_mono ds _ _ 0 65535 (ranks_ordered n) (by decide)

/-! ## The readers' points fit the field -/

theorem frame_lt (L : Lattice) (i : Nat) (hi : i < L.size) (hr : 0 < L.rows) (hc : 0 < L.columns) :
    L.frame i < L.frames := by
  unfold frame
  rw [Nat.div_lt_iff_lt_mul hr, Nat.div_lt_iff_lt_mul hc]
  unfold size at hi
  exact hi

theorem pointsOf_fit (L : Lattice) (marked : Nat → Bool) (he : empty L = false) :
    pointsFit L (pointsOf L marked) = true := by
  have hr : 0 < L.rows := by
    simp only [empty, Bool.or_eq_false_iff, beq_eq_false_iff_ne] at he
    omega
  have hc : 0 < L.columns := by
    simp only [empty, Bool.or_eq_false_iff, beq_eq_false_iff_ne] at he
    omega
  unfold pointsFit
  rw [List.all_eq_true]
  intro p hp
  simp only [pointsOf, List.mem_filterMap, List.mem_range] at hp
  obtain ⟨i, hi, hsome⟩ := hp
  split at hsome
  · cases hsome
    simp only [pointAt, Bool.and_eq_true]
    exact ⟨⟨⟨decide_eq_true (frame_lt L i hi hr hc), decide_eq_true (place_lt L i hr hc).1⟩,
      decide_eq_true (place_lt L i hr hc).2⟩, decide_eq_true (laneSub_lt _ _)⟩
  · cases hsome

theorem offered_strips (L : Lattice) (marked : Nat → Bool) (he : empty L = false) (ps : List CPoint)
    (h : offered L (pointsOf L marked) = some ps) : ∃ R k, pointStrip L ps = some (R, k) := by
  unfold offered at h
  split at h
  · cases h
  · cases h
    exact ⟨_, _, by simp only [pointStrip, pointsOf_fit L marked he, ↓reduceIte]; rfl⟩

theorem clipsRead_strips (top : Nat) (L : Lattice) (ps : List CPoint) (h : clipsRead top L = some ps) :
    ∃ R k, pointStrip L ps = some (R, k) := by
  unfold clipsRead at h
  split at h
  · cases h
  · rename_i he
    exact offered_strips L _ (by simpa using he) ps h

theorem impulsesRead_strips (L : Lattice) (ps : List CPoint) (h : impulsesRead L = some ps) :
    ∃ R k, pointStrip L ps = some (R, k) := by
  unfold impulsesRead at h
  split at h
  · cases h
  · rename_i he
    exact offered_strips L _ (by simpa using he) ps h

/-! ## The form that arto prices -/

theorem pointAt_address (L : Lattice) (i : Nat) : (pointAt L i).address L = i := index_place L i

/-- A reader's points rise strictly by their addresses. -/
theorem pointsOf_ascending (L : Lattice) (marked : Nat → Bool) :
    ((pointsOf L marked).map (·.address L)).Pairwise (· < ·) := by
  rw [List.pairwise_map]
  apply List.Pairwise.filterMap _ _ List.pairwise_lt_range
  intro a a' haa b hb b' hb'
  split at hb
  · split at hb'
    · cases hb
      cases hb'
      rw [pointAt_address, pointAt_address]
      exact haa
    · cases hb'
  · cases hb

/-- The gaps of the addresses: each less the one before it, from `last`. -/
def gapsFrom : List Nat → Nat → List Nat
  | [], _ => []
  | a :: as, last => (a - last) :: gapsFrom as a

/-- The addresses from their gaps. -/
def ungapsFrom : List Nat → Nat → List Nat
  | [], _ => []
  | g :: gs, last => (last + g) :: ungapsFrom gs (last + g)

theorem gaps_restore (as : List Nat) (last : Nat) (h : as.Pairwise (· < ·)) (hl : ∀ a ∈ as, last ≤ a) :
    ungapsFrom (gapsFrom as last) last = as := by
  induction as generalizing last with
  | nil => rfl
  | cons a rest ih =>
    rw [List.pairwise_cons] at h
    have ha := hl a List.mem_cons_self
    simp only [gapsFrom, ungapsFrom, Nat.add_sub_cancel' ha, List.cons.injEq, true_and]
    exact ih a h.2 (fun b hb => Nat.le_of_lt (h.1 b hb))

theorem gaps_lt (as : List Nat) (last B : Nat) (hb : ∀ a ∈ as, a < B) : ∀ g ∈ gapsFrom as last, g < B := by
  induction as generalizing last with
  | nil => intro g hg; cases hg
  | cons a rest ih =>
    intro g hg
    simp only [gapsFrom, List.mem_cons] at hg
    rcases hg with rfl | hg
    · exact Nat.lt_of_le_of_lt (Nat.sub_le a last) (hb a List.mem_cons_self)
    · exact ih a (fun b h => hb b (List.mem_cons_of_mem a h)) g hg

/-- The three words of a gap, as arto writes them: `after >> 32`, `after >> 16` and `after`, each cast to 16 bits. -/
def split48 (g : Nat) : Nat × Nat × Nat := (g / 2 ^ 32 % 2 ^ 16, g / 2 ^ 16 % 2 ^ 16, g % 2 ^ 16)

/-- A gap from its three words. -/
def join48 (w : Nat × Nat × Nat) : Nat := w.1 * 2 ^ 32 + w.2.1 * 2 ^ 16 + w.2.2

theorem join_split (g : Nat) (h : g < 2 ^ 48) : join48 (split48 g) = g := by
  unfold join48 split48
  simp only
  omega

/-- The addresses of a reader's points come back from the three words of their gaps, where the field holds at most
2^48 samples. -/
theorem priced_restore (L : Lattice) (marked : Nat → Bool) (hsize : L.size ≤ 2 ^ 48) :
    let addresses := (pointsOf L marked).map (·.address L)
    ungapsFrom ((gapsFrom addresses 0).map (fun g => join48 (split48 g))) 0 = addresses := by
  intro addresses
  have hlt : ∀ a ∈ addresses, a < 2 ^ 48 := by
    intro a ha
    simp only [addresses, pointsOf, List.mem_map, List.mem_filterMap, List.mem_range] at ha
    obtain ⟨p, ⟨i, hi, hsome⟩, rfl⟩ := ha
    split at hsome
    · cases hsome
      rw [pointAt_address]
      omega
    · cases hsome
  have hmap : (gapsFrom addresses 0).map (fun g => join48 (split48 g)) = gapsFrom addresses 0 := by
    rw [List.map_congr_left (fun g hg => join_split g (gaps_lt addresses 0 _ hlt g hg)), List.map_id']
  rw [hmap]
  exact gaps_restore addresses 0 (pointsOf_ascending L marked) (fun a _ => Nat.zero_le a)

/-! ## The two formulas -/

/-- The formula of the clipped samples at a top, with a witness that the caller checks by `decide`. -/
def clipsFormula (top : Nat) (w : Lattice) (hw : w.Valid) (ht : takes (clipsRead top) pointStrip w = true) :
    Formula where
  name := "the clipped samples"
  places := [22]
  kind := .sparse
  shapes := [.coordinate]
  Term := List CPoint
  read := clipsRead top
  strip := pointStrip
  restore := pointRestore
  strip_valid := pointStrip_valid
  restore_strip := pointRestore_strip
  read_strips := fun L t _ h => clipsRead_strips top L t h
  witness := w
  witness_valid := hw
  witness_takes := ht

/-- A row of three samples whose first sits at the clip of 0. -/
def clippedRow : Lattice := ⟨1, 1, 3, [0, 7, 9]⟩

/-- A row of three samples whose first sits at the top of 8 bits. -/
def clippedTop : Lattice := ⟨1, 1, 3, [255, 7, 9]⟩

/-- "the clipped samples" of a parent of one byte. -/
def clips8 : Formula := clipsFormula 255 clippedTop (by decide) (by decide)

/-- "the clipped samples" of a parent of two bytes. -/
def clips16 : Formula := clipsFormula 65535 clippedRow (by decide) (by decide)

/-- Five samples at 10, the last one at 90. -/
def spike : Lattice := ⟨1, 1, 5, [10, 10, 10, 10, 90]⟩

/-- "the impulses": rows 31 and 10. -/
def impulses : Formula where
  name := "the impulses"
  places := [31, 10]
  kind := .sparse
  shapes := [.coordinate]
  Term := List CPoint
  read := impulsesRead
  strip := pointStrip
  restore := pointRestore
  strip_valid := pointStrip_valid
  restore_strip := pointRestore_strip
  read_strips := fun L t _ h => impulsesRead_strips L t h
  witness := spike
  witness_valid := by decide
  witness_takes := by decide

/-! ## Rows -/

/-- The clip at 0 takes the value 0 - 7, and the strip leaves the prediction 7 there. -/
example : clipsRead 65535 clippedRow = some [⟨0, 0, 0, 65529⟩] ∧
    pointStrip clippedRow [⟨0, 0, 0, 65529⟩] = some (⟨1, 1, 3, [7, 7, 9]⟩, [⟨0, 0, 0, 65529⟩]) := by
  decide

/-- The spike's fence is 0, and its point is 80 at column 4. -/
example : fence spike = 0 ∧ impulsesRead spike = some [⟨0, 0, 4, 80⟩] := by decide

/-- On a field where the reader marks every sample, the marks pass the room, and arto offers nothing. -/
example : clipsRead 255 ⟨1, 1, 2, [0, 0]⟩ = none := by decide

/-- The strip refuses a point past the field. -/
example : pointStrip spike [⟨0, 1, 0, 3⟩] = none := by decide

end NoiseCatalog.Formulas
