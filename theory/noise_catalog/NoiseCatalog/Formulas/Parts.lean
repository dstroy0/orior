/-
orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
-/
import NoiseCatalog.Formulas.Groups

/-!
# A term of parts, where the price picks the count

`noise_row_medians_read` splits each row into the outputs of a detector, and `noise_pages_read` splits the frames into
integrations. No reading of the samples gives the count. The sieve prices each count that fits on a crop, and takes the
least (`arto_sieve_parts_picked`). The coder kcr sets that price, and this model does not hold kcr. The pick here is
thus any function of the field, and each theorem holds for every pick.

- `splitRestore_strip`: the restore of the strip gives the field back, for any count that `noise_term_fits` takes.
- `splitRead_strips`: the strip takes each term that the reader reads, under any pick.
- `outputBands` and `resetPages`: the two readers of arto, each with a witness that no pick can spoil.
-/

namespace NoiseCatalog.Formulas

open NoiseCatalog Lattice

/-- A grouping for each count of parts. `held` is the test of `noise_term_fits`, and `offered` the narrower one of
`arto_sieve_parts_fit`. `first` stands in where a pick names no count that the reader offers. -/
structure Split where
  grouping : Nat → Grouping
  held : Nat → Lattice → Bool
  offered : Nat → Lattice → Bool
  first : Nat
  held_extent : ∀ p, ∀ L M : Lattice, L.SameExtent M → held p L = held p M
  offered_held : ∀ p L, offered p L = true → held p L = true

/-- The count that the reader takes. -/
def Split.taken (s : Split) (pick : Lattice → Nat) (L : Lattice) : Nat :=
  if s.offered (pick L) L then pick L else s.first

def splitRead (s : Split) (of : List Nat → Nat) (pick : Lattice → Nat) (L : Lattice) : Option (Nat × List Nat) :=
  if s.offered (s.taken pick L) L then (groupRead of (s.grouping (s.taken pick L)) L).map (Prod.mk (s.taken pick L))
  else none

def splitStrip (s : Split) (L : Lattice) (t : Nat × List Nat) : Option (Lattice × (Nat × List Nat)) :=
  if s.held t.1 L then (groupStrip (s.grouping t.1) L t.2).map (fun r => (r.1, (t.1, r.2))) else none

def splitRestore (s : Split) (R : Lattice) (t : Nat × List Nat) : Option Lattice :=
  if s.held t.1 R then groupRestore (s.grouping t.1) R t.2 else none

/-- What a strip of parts gives: the count holds, and the rest is that of the count's own grouping. -/
theorem splitStrip_some (s : Split) (L : Lattice) (t : Nat × List Nat) (R : Lattice) (k : Nat × List Nat)
    (h : splitStrip s L t = some (R, k)) :
    s.held t.1 L = true ∧ k.1 = t.1 ∧ groupStrip (s.grouping t.1) L t.2 = some (R, k.2) := by
  unfold splitStrip at h
  split at h
  · rename_i hh
    obtain ⟨r, hr, he⟩ := Option.map_eq_some_iff.mp h
    cases he
    exact ⟨hh, rfl, hr⟩
  · cases h

theorem splitStrip_valid (s : Split) (L : Lattice) (t : Nat × List Nat) (R : Lattice) (k : Nat × List Nat)
    (hv : L.Valid) (h : splitStrip s L t = some (R, k)) : R.Valid ∧ R.SameExtent L :=
  groupStrip_valid _ L t.2 R k.2 hv (splitStrip_some s L t R k h).2.2

theorem splitRestore_strip (s : Split) (L : Lattice) (t : Nat × List Nat) (R : Lattice) (k : Nat × List Nat)
    (hv : L.Valid) (h : splitStrip s L t = some (R, k)) : splitRestore s R k = some L := by
  obtain ⟨hh, hk, hs⟩ := splitStrip_some s L t R k h
  have he := (groupStrip_valid _ L t.2 R k.2 hv hs).2
  unfold splitRestore
  rw [hk, s.held_extent t.1 R L he, hh]
  exact groupRestore_strip _ L t.2 R k.2 hv hs

theorem splitRead_strips (s : Split) (of : List Nat → Nat) (pick : Lattice → Nat) (L : Lattice) (t : Nat × List Nat)
    (h : splitRead s of pick L = some t) : ∃ R k, splitStrip s L t = some (R, k) := by
  unfold splitRead at h
  split at h
  · rename_i ho
    obtain ⟨u, hu, rfl⟩ := Option.map_eq_some_iff.mp h
    obtain ⟨R, k, hs⟩ := groupRead_strips of _ L u hu
    exact ⟨R, (s.taken pick L, k), by simp [splitStrip, s.offered_held _ L ho, hs]⟩
  · cases h

/-- The witness of a split holds under any pick, since it holds under each count that the reader offers there. -/
theorem split_takes (s : Split) (of : List Nat → Nat) (pick : Lattice → Nat) (w : Lattice)
    (hf : s.offered s.first w = true)
    (ht : ∀ p, s.offered p w = true → takes (groupRead of (s.grouping p)) (groupStrip (s.grouping p)) w = true) :
    takes (splitRead s of pick) (splitStrip s) w = true := by
  have ho : s.offered (s.taken pick w) w = true := by
    unfold Split.taken
    split
    · assumption
    · exact hf
  have hp := ht _ ho
  unfold takes stripRead at hp ⊢
  simp only [splitRead, ho, ite_true]
  cases hr : groupRead of (s.grouping (s.taken pick w)) w with
  | none => rw [hr] at hp; cases hp
  | some u =>
    rw [hr] at hp
    simp only [Option.bind_some, Option.map_some, splitStrip, s.offered_held _ w ho, ite_true] at hp ⊢
    cases hs : groupStrip (s.grouping (s.taken pick w)) w u with
    | none => rw [hs] at hp; cases hp
    | some r => rw [hs] at hp; exact hp

/-- The formula of a split under any pick. -/
def splitFormula (name : String) (places : List Nat) (shapes : List Shape) (of : List Nat → Nat) (s : Split)
    (pick : Lattice → Nat) (w : Lattice) (hw : w.Valid) (hf : s.offered s.first w = true)
    (ht : ∀ p, s.offered p w = true → takes (groupRead of (s.grouping p)) (groupStrip (s.grouping p)) w = true) :
    Formula where
  name := name
  places := places
  kind := .additive
  shapes := shapes
  Term := Nat × List Nat
  read := splitRead s of pick
  strip := splitStrip s
  restore := splitRestore s
  strip_valid := splitStrip_valid s
  restore_strip := splitRestore_strip s
  read_strips := fun L t _ h => splitRead_strips s of pick L t h
  witness := w
  witness_valid := hw
  witness_takes := split_takes s of pick w hf ht

/-! ## The two readers -/

/-- The outputs: a count of 1, 2, 4, 8 or 16 that divides the columns and leaves 16 of them to an output at least. -/
def outputSplit : Split where
  grouping := outputRows
  held p L := decide (p ∣ L.columns) && decide (0 < p)
  offered p L := [1, 2, 4, 8, 16].contains p && decide (p ∣ L.columns) && decide (16 ≤ L.columns / p)
  first := 1
  held_extent p L M h := by simp only [h.2.2]
  offered_held p L h := by
    simp only [Bool.and_eq_true, decide_eq_true_eq, List.contains_eq_mem, List.mem_cons, List.not_mem_nil,
      or_false] at h ⊢
    exact ⟨h.1.2, by omega⟩

/-- The integrations: a count of 2 or more that divides the frames and leaves 2 reads to an integration at least. The
sieve tries 2 to 4, and takes any count that the axes of the file name. -/
def integrationSplit : Split where
  grouping := integrations
  held p L := decide (p ∣ L.frames) && decide (0 < p)
  offered p L := decide (2 ≤ p) && decide (p ∣ L.frames) && decide (2 ≤ L.frames / p)
  first := 2
  held_extent p L M h := by simp only [h.1]
  offered_held p L h := by
    simp only [Bool.and_eq_true, decide_eq_true_eq] at h ⊢
    exact ⟨h.1.2, by omega⟩

/-- One row of 32 columns, all 5. Each count that fits leaves a rest of 0. -/
def evenRow : Lattice := ⟨1, 1, 32, List.replicate 32 5⟩

/-- "the row bands of each output", the 1/f noise that each output adds of its own. -/
def outputBands (pick : Lattice → Nat) : Formula :=
  splitFormula "the row bands of each output" [37] [.depth] median outputSplit pick evenRow (by decide) (by decide)
    (by
      intro p h
      have hp : p ∈ [1, 2, 4, 8, 16] := by
        simp only [outputSplit, Bool.and_eq_true, List.contains_eq_mem, decide_eq_true_eq] at h
        exact h.1.1
      revert h
      revert p
      decide +kernel)

/-- "the image of each integration", the draw of the reset that the reads of one integration share. -/
def resetPages (pick : Lattice → Nat) : Formula :=
  splitFormula "the image of each integration" [39] [.page] rounded integrationSplit pick twoResets (by decide)
    (by decide)
    (by
      intro p h
      have hp : p = 2 := by
        simp only [integrationSplit, twoResets, Bool.and_eq_true, decide_eq_true_eq] at h
        obtain ⟨⟨h1, h2⟩, h3⟩ := h
        have := Nat.le_of_dvd (by decide) h2
        have : p = 2 ∨ p = 3 ∨ p = 4 := by omega
        rcases this with rfl | rfl | rfl
        · rfl
        · omega
        · omega
      subst hp
      decide)

/-- The C's own cases, `test_parts` of `noise_catalog_test.c`: the medians of two outputs, and the images of two
integrations. -/
example : groupRead median (outputRows 2) twoOutputs = some [3, 9, 5, 1] ∧
    groupRead rounded (integrations 2) twoResets = some [10, 20, 14, 17] := by decide

end NoiseCatalog.Formulas
