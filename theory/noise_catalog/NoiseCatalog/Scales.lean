import NoiseCatalog.Strip

/-!
# The scale strips and the points

A scale strip maps the samples of a field onto a smaller alphabet and back. Two of them have readers in the C
instrument. The step takes each sample less the least sample, over the greatest common divisor of those differences.
The ranks take each sample to its place among the values present. C21 of the compression table asks that such a map
is a bijection on the samples that it takes. These theorems give that bijection.

A coordinate term changes one sample at each of its points. Its points restore in any order, since each point
touches its own sample alone.

- `step_divides`: the step that the reader reads divides each sample less the least.
- `step_restore_strip`: the restore of the step gives each sample back.
- `step_strip_le`: a quotient is never above its sample, and so the strip stays in the lane.
- `steps_restore_strip`: the same over a whole frame.
- `rank_restore_strip`: the value at a sample's rank is the sample.
- `rank_lt`: a rank lies below the count of the values present.
- `site_lt`: a site of a mosaic of side `s` lies below `s * s`.
- `site_rank_restore_strip`: the ranks at each site, each site with a table of its own, restore.
- `remainder_restore_strip`: a quotient by the step and its remainder restore the sample, on the grid or off it.
- `remainder_lt`: a remainder lies below the step.
- `remainder_quotient_le`: a quotient is never above its sample.
- `points_commute`: the strips at two places apart commute.
-/

namespace NoiseCatalog

/-- The step of a frame over its least sample `m`: the greatest common divisor of each sample less `m`. -/
def stepOf (m : Nat) : List Nat → Nat
  | [] => 0
  | v :: vs => Nat.gcd (v - m) (stepOf m vs)

/-- The strip of the step: a sample less the least, over the step. -/
def stepStrip (m g v : Nat) : Nat := (v - m) / g

/-- The restore of the step: the least plus the step times the quotient. -/
def stepRestore (m g q : Nat) : Nat := m + g * q

theorem step_divides (m : Nat) (vs : List Nat) : ∀ v ∈ vs, stepOf m vs ∣ v - m := by
  induction vs with
  | nil => simp
  | cons a rest ih =>
    intro v hv
    simp only [List.mem_cons] at hv
    rcases hv with rfl | hr
    · exact Nat.gcd_dvd_left _ _
    · exact Nat.dvd_trans (Nat.gcd_dvd_right _ _) (ih v hr)

theorem step_restore_strip (m g v : Nat) (hm : m ≤ v) (hg : g ∣ v - m) : stepRestore m g (stepStrip m g v) = v := by
  unfold stepRestore stepStrip
  rw [Nat.mul_div_cancel' hg]
  omega

theorem step_strip_le (m g v : Nat) : stepStrip m g v ≤ v :=
  Nat.le_trans (Nat.div_le_self _ _) (Nat.sub_le _ _)

theorem steps_restore_strip (m : Nat) (vs : List Nat) (hm : ∀ v ∈ vs, m ≤ v) :
    (vs.map (stepStrip m (stepOf m vs))).map (stepRestore m (stepOf m vs)) = vs := by
  rw [List.map_map]
  conv => rhs; rw [← List.map_id vs]
  apply List.map_congr_left
  intro v hv
  exact step_restore_strip m _ v (hm v hv) (step_divides m vs v hv)

/-- A frame of one value has the step 0, and the C reader then takes the step 1. Each sample less the least is 0, and
every step divides 0. -/
example : stepOf 7 [7, 7] = 0 ∧ stepRestore 7 1 (stepStrip 7 1 7) = 7 := by decide

/-- The case of the unit test: 10, 14, 18 and 30 have the least 10 and the step 4, and strip to 0, 1, 2 and 5. -/
example : stepOf 10 [10, 14, 18, 30] = 4 ∧ [10, 14, 18, 30].map (stepStrip 10 4) = [0, 1, 2, 5] := by decide

/-- The rank of a sample: its place among the values present. -/
def rankOf (vs : List Nat) (v : Nat) : Nat := vs.idxOf v

theorem rank_lt (vs : List Nat) (v : Nat) (hv : v ∈ vs) : rankOf vs v < vs.length :=
  List.idxOf_lt_length_of_mem hv

theorem rank_restore_strip (vs : List Nat) (v : Nat) (hv : v ∈ vs) :
    vs[rankOf vs v]'(rank_lt vs v hv) = v :=
  List.getElem_idxOf (rank_lt vs v hv)

/-- The case of the unit test: 500, 7, 500 and 9000 rank to 1, 0, 1 and 2 among 7, 500 and 9000. -/
example : [500, 7, 500, 9000].map (rankOf [7, 500, 9000]) = [1, 0, 1, 2] := by decide

/-- The site of a sample in a color mosaic of side `s`: the remainders of its row and its column by `s`. A Bayer
mosaic has the side 2 and four sites. -/
def siteOf (s row column : Nat) : Nat := (row % s) * s + column % s

theorem site_lt (s row column : Nat) (hs : 0 < s) : siteOf s row column < s * s := by
  unfold siteOf
  have hr : row % s + 1 ≤ s := Nat.mod_lt row hs
  have hc : column % s < s := Nat.mod_lt column hs
  calc (row % s) * s + column % s < (row % s) * s + s := Nat.add_lt_add_left hc _
    _ = (row % s + 1) * s := (Nat.succ_mul _ _).symm
    _ ≤ s * s := Nat.mul_le_mul_right s hr

/-- Each site holds a table of its own. The rank of a sample among the values of its site restores to the sample. -/
theorem site_rank_restore_strip (tables : Nat → List Nat) (k v : Nat) (hv : v ∈ tables k) :
    (tables k)[rankOf (tables k) v]'(rank_lt (tables k) v hv) = v :=
  rank_restore_strip (tables k) v hv

/-- A mosaic of side 2: the four samples of a square fall on the four sites. -/
example : [siteOf 2 0 0, siteOf 2 0 1, siteOf 2 1 0, siteOf 2 1 1] = [0, 1, 2, 3] := by decide

/-- The strip of a step with its remainders: a sample less the least, as its quotient by the step and its remainder.
The step need not divide every sample less the least. A sample off the grid keeps its offset in the remainder. -/
def remainderStrip (m g v : Nat) : Nat × Nat := ((v - m) / g, (v - m) % g)

/-- The restore: the least, plus the step times the quotient, plus the remainder. -/
def remainderRestore (m g : Nat) (qr : Nat × Nat) : Nat := m + g * qr.1 + qr.2

theorem remainder_restore_strip (m g v : Nat) (hm : m ≤ v) : remainderRestore m g (remainderStrip m g v) = v := by
  unfold remainderRestore remainderStrip
  rw [Nat.add_assoc, Nat.div_add_mod]
  omega

theorem remainder_lt (m g v : Nat) (hg : 0 < g) : (remainderStrip m g v).2 < g :=
  Nat.mod_lt _ hg

theorem remainder_quotient_le (m g v : Nat) : (remainderStrip m g v).1 ≤ v :=
  Nat.le_trans (Nat.div_le_self _ _) (Nat.sub_le _ _)

/-- A case over the least 0 and the step 4. The samples 12, 13 and 16 strip to the quotients 3, 3 and 4. Their
remainders are 0, 1 and 0, and each sample restores. -/
example : [12, 13, 16].map (remainderStrip 0 4) = [(3, 0), (3, 1), (4, 0)] ∧
    [12, 13, 16].map (fun v => remainderRestore 0 4 (remainderStrip 0 4 v)) = [12, 13, 16] := by decide

/-- The strip at one point: the sample at place `i` less the point's value, in the lane. -/
def pointStrip (f : Nat → Lane) (i : Nat) (v : Lane) : Nat → Lane := fun k => if k = i then f i - v else f k

theorem points_commute (f : Nat → Lane) (i j : Nat) (v w : Lane) (h : i ≠ j) :
    pointStrip (pointStrip f i v) j w = pointStrip (pointStrip f j w) i v := by
  funext k
  unfold pointStrip
  by_cases hi : k = i <;> by_cases hj : k = j <;> simp_all

end NoiseCatalog
