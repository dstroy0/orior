/-
orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
-/
import NoiseCatalog.Formulas.Scales

/-!
# A term of one value for each group of samples

A readout shares a draw among the samples that it reads together. The bands of the 1/f noise differ from one output of
a detector to the next. The reset of a pixel gives one draw to each read of its integration. Each such term holds one
value for each group of samples, and only the grouping differs.

`Grouping` is that map: the group of each index, and the count of groups. It reads the extent of the lattice alone, and
so the restore finds the same groups as the strip. A new category of this kind gives its grouping and a witness, and
`groupFormula` gives it the proofs.

- `groupRestore_strip`: the restore of the strip gives the lattice back, for any grouping and any values.
- `groupRead_strips`: the strip takes each term that the reader reads.
- `median_mem` and `median_half`: the lower median of a group is one of its samples, and half of them lie at it or
  below it.
- `median_least`: no other value gives the samples of a group a smaller sum of distances.
- `outputRows` and `integrations`: the rows of each output of a detector, and the images of its integrations.
  The sieve picks the count of each by price, and `Parts.lean` gives their formulas under any pick.
- `columnParity`: the bands of the even and the odd columns of each output (ACN).
-/

namespace NoiseCatalog.Formulas

open NoiseCatalog Lattice

/-- The group of the sample at each index, and the count of groups, both from the extent alone. -/
structure Grouping where
  count : Lattice → Nat
  group : Lattice → Nat → Nat
  extent : ∀ L M : Lattice, L.SameExtent M → count L = count M ∧ group L = group M

/-- The values of a term, one for each group. -/
def groupFits (g : Grouping) (L : Lattice) (t : List Nat) : Bool := t.length == g.count L && t.all (· < laneWords)

def groupStrip (g : Grouping) (L : Lattice) (t : List Nat) : Option (Lattice × List Nat) :=
  if groupFits g L t then some (subAt L (fun i => t.getD (g.group L i) 0), t) else none

def groupRestore (g : Grouping) (R : Lattice) (t : List Nat) : Option Lattice :=
  if groupFits g R t then some (addAt R (fun i => t.getD (g.group R i) 0)) else none

theorem groupStrip_takes (g : Grouping) (L : Lattice) (t : List Nat) (h : groupFits g L t = true) :
    ∃ R k, groupStrip g L t = some (R, k) := ⟨_, _, ite_eq_left h⟩

theorem groupStrip_valid (g : Grouping) (L : Lattice) (t : List Nat) (R : Lattice) (k : List Nat) (hv : L.Valid)
    (h : groupStrip g L t = some (R, k)) : R.Valid ∧ R.SameExtent L := by
  unfold groupStrip at h
  split at h
  · cases h
    exact ⟨subAt_valid L _ hv, ⟨rfl, rfl, rfl⟩⟩
  · cases h

theorem groupRestore_strip (g : Grouping) (L : Lattice) (t : List Nat) (R : Lattice) (k : List Nat) (hv : L.Valid)
    (h : groupStrip g L t = some (R, k)) : groupRestore g R k = some L := by
  unfold groupStrip at h
  split at h
  · rename_i hf
    cases h
    obtain ⟨hc, hg⟩ := g.extent (subAt L fun i => t.getD (g.group L i) 0) L ⟨rfl, rfl, rfl⟩
    have hf' : groupFits g (subAt L fun i => t.getD (g.group L i) 0) t = true := by
      unfold groupFits at hf ⊢
      rw [hc]
      exact hf
    simp only [groupRestore, hf', ite_true, hg]
    exact congrArg some (addAt_subAt L _ hv)
  · cases h

/-! ## The reader -/

/-- The lower median: the least of the values that half of them do not pass. -/
def median (l : List Nat) : Nat := (l.filter fun v => l.length ≤ 2 * (l.filter (· ≤ v)).length).foldl min 65535

theorem foldl_min_mem (l : List Nat) (a : Nat) : l.foldl min a = a ∨ l.foldl min a ∈ l := by
  induction l generalizing a with
  | nil => exact .inl rfl
  | cons x l ih =>
    rw [List.foldl_cons]
    rcases ih (min a x) with h | h
    · rw [h]
      rcases Nat.le_total a x with hx | hx
      · exact .inl (Nat.min_eq_left hx)
      · exact .inr (by rw [Nat.min_eq_right hx]; exact List.mem_cons_self)
    · exact .inr (List.mem_cons_of_mem x h)

/-- A list has a greatest value, and no value passes it. -/
theorem greatest (l : List Nat) (h : l ≠ []) : ∃ v ∈ l, ∀ w ∈ l, w ≤ v := by
  induction l with
  | nil => exact absurd rfl h
  | cons x l ih =>
    by_cases hl : l = []
    · subst hl
      exact ⟨x, by simp, by simp⟩
    · obtain ⟨v, hv, hm⟩ := ih hl
      rcases Nat.le_total x v with hx | hx
      · exact ⟨v, List.mem_cons_of_mem x hv, fun w hw => by
          rcases List.mem_cons.mp hw with rfl | hw
          · exact hx
          · exact hm w hw⟩
      · exact ⟨x, List.mem_cons_self, fun w hw => by
          rcases List.mem_cons.mp hw with rfl | hw
          · exact Nat.le_refl _
          · exact Nat.le_trans (hm w hw) hx⟩

/-- The median of a group in the lane is one of its samples, and half of them lie at it or below it. -/
theorem median_spec (l : List Nat) (h : l ≠ []) (hl : ∀ v ∈ l, v < laneWords) :
    median l ∈ l ∧ l.length ≤ 2 * (l.filter (· ≤ median l)).length := by
  have key : median l ∈ l.filter fun v => l.length ≤ 2 * (l.filter (· ≤ v)).length := by
    obtain ⟨v, hv, hm⟩ := greatest l h
    have hin : v ∈ l.filter fun v => l.length ≤ 2 * (l.filter (· ≤ v)).length := by
      refine List.mem_filter.mpr ⟨hv, decide_eq_true ?_⟩
      have : l.filter (· ≤ v) = l := List.filter_eq_self.mpr fun w hw => decide_eq_true (hm w hw)
      rw [this]
      omega
    rcases foldl_min_mem (l.filter fun v => l.length ≤ 2 * (l.filter (· ≤ v)).length) 65535 with h1 | h1
    · have h2 := foldl_min_le (l.filter fun v => l.length ≤ 2 * (l.filter (· ≤ v)).length) 65535 v hin
      have h3 := hl v hv
      unfold laneWords at h3
      have h4 : v = median l := by
        unfold median
        rw [h1] at h2 ⊢
        omega
      rw [← h4]
      exact hin
    · exact h1
  obtain ⟨h1, h2⟩ := List.mem_filter.mp key
  exact ⟨h1, of_decide_eq_true h2⟩

theorem median_mem (l : List Nat) (h : l ≠ []) (hl : ∀ v ∈ l, v < laneWords) : median l ∈ l := (median_spec l h hl).1

theorem median_half (l : List Nat) (h : l ≠ []) (hl : ∀ v ∈ l, v < laneWords) :
    l.length ≤ 2 * (l.filter (· ≤ median l)).length := (median_spec l h hl).2

/-! ## What the median pays -/

/-- The distance of two values. -/
def dist (a b : Nat) : Nat := (a - b) + (b - a)

/-- The sum of the distances of the samples to one value: what the magnitudes of the rest add to. -/
def spread (l : List Nat) (c : Nat) : Nat := (l.map fun v => dist v c).sum

theorem spread_up (l : List Nat) (m c : Nat) (h : m ≤ c) :
    spread l m + (c - m) * (l.filter (· ≤ m)).length ≤ spread l c + (c - m) * (l.length - (l.filter (· ≤ m)).length) := by
  induction l with
  | nil => simp [spread]
  | cons v l ih =>
    have hle := List.length_filter_le (fun v => decide (v ≤ m)) l
    unfold spread at ih ⊢
    simp only [List.map_cons, List.sum_cons, List.length_cons]
    by_cases hv : v ≤ m
    · simp only [List.filter_cons, hv, decide_true, ↓reduceIte, List.length_cons, Nat.mul_add, Nat.mul_one,
        Nat.add_sub_add_right]
      unfold dist at ih ⊢
      omega
    · simp only [List.filter_cons, hv, decide_false, Bool.false_eq_true, ↓reduceIte]
      rw [show l.length + 1 - (l.filter fun v => decide (v ≤ m)).length =
        l.length - (l.filter fun v => decide (v ≤ m)).length + 1 by omega, Nat.mul_add, Nat.mul_one]
      unfold dist at ih ⊢
      omega

theorem spread_down (l : List Nat) (m c : Nat) (h : c ≤ m) :
    spread l m + (m - c) * (l.length - (l.filter (· < m)).length) ≤ spread l c + (m - c) * (l.filter (· < m)).length := by
  induction l with
  | nil => simp [spread]
  | cons v l ih =>
    have hle := List.length_filter_le (fun v => decide (v < m)) l
    unfold spread at ih ⊢
    simp only [List.map_cons, List.sum_cons, List.length_cons]
    by_cases hv : v < m
    · simp only [List.filter_cons, hv, decide_true, ↓reduceIte, List.length_cons, Nat.mul_add, Nat.mul_one,
        Nat.add_sub_add_right]
      unfold dist at ih ⊢
      omega
    · simp only [List.filter_cons, hv, decide_false, Bool.false_eq_true, ↓reduceIte]
      rw [show l.length + 1 - (l.filter fun v => decide (v < m)).length =
        l.length - (l.filter fun v => decide (v < m)).length + 1 by omega, Nat.mul_add, Nat.mul_one]
      unfold dist at ih ⊢
      omega

/-- Half of the samples at most lie below the lower median. -/
theorem median_below (l : List Nat) :
    2 * (l.filter (· < median l)).length ≤ l.length := by
  by_cases h : l.filter (· < median l) = []
  · simp [h]
  · obtain ⟨w, hw, hm⟩ := greatest _ h
    obtain ⟨h1, h2⟩ := List.mem_filter.mp hw
    have h2 := of_decide_eq_true h2
    have h3 : l.filter (· < median l) = l.filter (· ≤ w) := by
      apply List.filter_congr
      intro v hv
      by_cases h4 : v < median l
      · have := hm v (List.mem_filter.mpr ⟨hv, decide_eq_true h4⟩)
        simp [h4, this]
      · have : ¬ v ≤ w := by omega
        simp [h4, this]
    rw [h3]
    apply Classical.byContradiction
    intro h5
    have h6 : w ∈ l.filter fun v => l.length ≤ 2 * (l.filter (· ≤ v)).length :=
      List.mem_filter.mpr ⟨h1, decide_eq_true (by omega)⟩
    have h7 : median l ≤ w := by
      unfold median
      exact foldl_min_le _ _ w h6
    exact absurd h2 (Nat.not_lt.mpr h7)

/-- **The median pays the least.** No other value, the mean included, gives the samples of a group a smaller sum of
distances. -/
theorem median_least (l : List Nat) (hl : ∀ v ∈ l, v < laneWords) (c : Nat) : spread l (median l) ≤ spread l c := by
  by_cases h0 : l = []
  · subst h0
    simp [spread]
  · rcases Nat.le_total (median l) c with h | h
    · have h1 := spread_up l (median l) c h
      have h2 := median_half l h0 hl
      have h3 := Nat.mul_le_mul_left (c - median l)
        (show l.length - (l.filter (· ≤ median l)).length ≤ (l.filter (· ≤ median l)).length by omega)
      omega
    · have h1 := spread_down l (median l) c h
      have h2 := median_below l
      have h3 := Nat.mul_le_mul_left (median l - c)
        (show (l.filter (· < median l)).length ≤ l.length - (l.filter (· < median l)).length by omega)
      omega

/-- The samples of the group `j`. -/
def members (g : Grouping) (L : Lattice) (j : Nat) : List Nat :=
  ((List.range L.size).filter fun i => g.group L i == j).map (sampleAt L)

/-- The rounded mean of a group, as `noise_page_read` gives it. -/
def rounded (l : List Nat) : Nat := roundedMean l.sum l.length

/-- The value of each group under `of`: the median, the rounded mean, or any other. -/
def groupValues (of : List Nat → Nat) (g : Grouping) (L : Lattice) : List Nat :=
  (List.range (g.count L)).map fun j => of (members g L j)

/-- The least of the samples less the values of their groups: `noise_term_lowest` on a term of groups. -/
def groupLeast (g : Grouping) (L : Lattice) (t : List Nat) : Int :=
  ((List.range L.size).map fun i => (sampleAt L i : Int) - (t.getD (g.group L i) 0 : Int)).foldl min 65535

/-- The value of each group. Each value then rises by the least of the rest, as `termRead` does, and the least of the
rest is 0 where no sample wraps. -/
def groupRead (of : List Nat → Nat) (g : Grouping) (L : Lattice) : Option (List Nat) :=
  if empty L then none
  else some ((groupValues of g L).map fun v => laneAdd v (laneOf (groupLeast g L (groupValues of g L))))

theorem groupRead_strips (of : List Nat → Nat) (g : Grouping) (L : Lattice) (t : List Nat)
    (h : groupRead of g L = some t) :
    ∃ R k, groupStrip g L t = some (R, k) := by
  unfold groupRead at h
  split at h
  · cases h
  · cases h
    apply groupStrip_takes
    simp only [groupFits, groupValues, List.length_map, List.length_range, beq_self_eq_true, Bool.true_and, List.all_eq_true,
      List.mem_map]
    rintro v ⟨w, _, rfl⟩
    exact decide_eq_true (laneAdd_lt _ _)

/-- The formula of any grouping. A category gives its grouping and a witness that `decide` checks. -/
def groupFormula (name : String) (places : List Nat) (shapes : List Shape) (of : List Nat → Nat) (g : Grouping)
    (w : Lattice) (hw : w.Valid) (ht : takes (groupRead of g) (groupStrip g) w = true) : Formula where
  name := name
  places := places
  kind := .additive
  shapes := shapes
  Term := List Nat
  read := groupRead of g
  strip := groupStrip g
  restore := groupRestore g
  strip_valid := groupStrip_valid g
  restore_strip := groupRestore_strip g
  read_strips := fun L t _ h => groupRead_strips of g L t h
  witness := w
  witness_valid := hw
  witness_takes := ht

/-! ## The groupings of a detector -/

/-- One value for each row of each output. An output reads `columns / outputs` columns, as `noise_term_value` splits
them. -/
def outputRows (outputs : Nat) : Grouping where
  count L := L.frames * L.rows * outputs
  group L i := (L.frame i * L.rows + L.row i) * outputs + L.column i / (L.columns / outputs)
  extent L M h := by
    obtain ⟨h1, h2, h3⟩ := h
    simp [Lattice.frame, Lattice.row, Lattice.column, h1, h2, h3]

/-- One image for each of `parts` integrations, each of `frames / parts` reads. -/
def integrations (parts : Nat) : Grouping where
  count L := parts * (L.rows * L.columns)
  group L i := (L.frame i / (L.frames / parts) * L.rows + L.row i) * L.columns + L.column i
  extent L M h := by
    obtain ⟨h1, h2, h3⟩ := h
    simp [Lattice.frame, Lattice.row, Lattice.column, h1, h2, h3]

/-- One value for the even columns of each row of each output, and one for the odd. -/
def parityRows (outputs : Nat) : Grouping where
  count L := L.frames * L.rows * outputs * 2
  group L i := ((L.frame i * L.rows + L.row i) * outputs + L.column i / (L.columns / outputs)) * 2 + L.column i % 2
  extent L M h := by
    obtain ⟨h1, h2, h3⟩ := h
    simp [Lattice.frame, Lattice.row, Lattice.column, h1, h2, h3]

/-- One frame of two rows of four columns, with two outputs. Each output of each row has a level of its own. -/
def twoOutputs : Lattice := ⟨1, 2, 4, [3, 3, 9, 9, 5, 5, 1, 1]⟩

/-- Two integrations of two reads of two pixels. Each integration starts at a new draw. -/
def twoResets : Lattice := ⟨4, 1, 2, [10, 20, 10, 20, 14, 17, 14, 17]⟩

/-- One row of four columns, where the odd columns lie above the even. -/
def twoParities : Lattice := ⟨1, 1, 4, [3, 8, 3, 8]⟩

/-- "the bands of the column parities", the category that detectors call ACN. -/
def columnParity : Formula :=
  groupFormula "the bands of the column parities" [38] [.depth] median (parityRows 1) twoParities (by decide) (by decide)

/-- The medians of `twoOutputs` are 3, 9, 5 and 1, and the rest is 0 at each sample. -/
example : groupRead median (outputRows 2) twoOutputs = some [3, 9, 5, 1] ∧
    (groupStrip (outputRows 2) twoOutputs [3, 9, 5, 1]).map (·.1.samples) = some [0, 0, 0, 0, 0, 0, 0, 0] := by decide

/-- A far sample moves a mean and leaves a median: the row 4, 4, 4, 88 has the mean 25 and the median 4. -/
example : median [4, 4, 4, 88] = 4 ∧ roundedMean (4 + 4 + 4 + 88) 4 = 25 := by decide

end NoiseCatalog.Formulas
