/-
orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
-/
import NoiseCatalog.Formulas.Term

/-!
# A term that predicts each sample from the samples before it

Some noise is the echo of a signal that the detector already gave. Persistence is the charge that a bright frame leaves
in the traps of a pixel, and the later frames release it. A charge trail is the charge that traps take from a bright
pixel during the transfer, and the pixels after it receive it. Both follow from samples that come earlier in one order.

A strip can then take the prediction out of each sample, and the restore can make the same prediction again. When the
restore reaches a sample, it already holds each sample before it. The prediction may be any function of them. It may
round, clip or branch, and the strip stays a bijection.

- `causalRestore_strip`: the restore of the strip gives the samples back, for any predictor.
- `causalStrip_restore`: the strip of the restore gives the rest back. The strip is thus a bijection on the lane.
- `causalFormula`: any predictor, reader and witness make a formula, with the proofs in place.
- `persistence` and `chargeTrail`: two predictors with a witness each.
-/

namespace NoiseCatalog.Formulas

open NoiseCatalog Lattice

/-- The strip, sample by sample: each less the prediction from `past`, the samples before it. -/
def causalStrip (predict : List Nat → Nat) : List Nat → List Nat → List Nat
  | _, [] => []
  | past, v :: rest => laneSub v (predict past) :: causalStrip predict (past ++ [v]) rest

/-- The restore, sample by sample: each sample that it gives joins the past of the next. -/
def causalRestore (predict : List Nat → Nat) : List Nat → List Nat → List Nat
  | _, [] => []
  | past, r :: rest => laneAdd r (predict past) :: causalRestore predict (past ++ [laneAdd r (predict past)]) rest

theorem causalStrip_length (predict : List Nat → Nat) (past l : List Nat) :
    (causalStrip predict past l).length = l.length := by
  induction l generalizing past with
  | nil => rfl
  | cons v l ih => simp [causalStrip, ih]

theorem causalStrip_lane (predict : List Nat → Nat) (past l : List Nat) :
    ∀ v ∈ causalStrip predict past l, v < laneWords := by
  induction l generalizing past with
  | nil => simp [causalStrip]
  | cons v l ih =>
    intro w hw
    rcases List.mem_cons.mp hw with rfl | hw
    · exact laneSub_lt _ _
    · exact ih _ w hw

/-- The restore of the strip gives the samples back, for any predictor. -/
theorem causalRestore_strip (predict : List Nat → Nat) (past l : List Nat) (hl : ∀ v ∈ l, v < laneWords) :
    causalRestore predict past (causalStrip predict past l) = l := by
  induction l generalizing past with
  | nil => rfl
  | cons v l ih =>
    have h := laneAdd_laneSub v (predict past) (hl v List.mem_cons_self)
    simp only [causalStrip, causalRestore, h, ih (past ++ [v]) fun w hw => hl w (List.mem_cons_of_mem v hw)]

/-- The strip of the restore gives the rest back. -/
theorem causalStrip_restore (predict : List Nat → Nat) (past l : List Nat) (hl : ∀ v ∈ l, v < laneWords) :
    causalStrip predict past (causalRestore predict past l) = l := by
  induction l generalizing past with
  | nil => rfl
  | cons r l ih =>
    have h := laneSub_laneAdd r (predict past) (hl r List.mem_cons_self)
    simp only [causalStrip, causalRestore, h, ih _ fun w hw => hl w (List.mem_cons_of_mem r hw)]

/-! ## The formula of any predictor -/

/-- A predictor over a lattice: it reads the extent, the term and the samples before the one it predicts. -/
structure Predictor (Term : Type) where
  predict : Lattice → Term → List Nat → Nat
  extent : ∀ L M : Lattice, L.SameExtent M → predict L = predict M

def predictStrip {Term : Type} (p : Predictor Term) (L : Lattice) (t : Term) : Option (Lattice × Term) :=
  some ({ L with samples := causalStrip (p.predict L t) [] L.samples }, t)

def predictRestore {Term : Type} (p : Predictor Term) (R : Lattice) (t : Term) : Option Lattice :=
  some { R with samples := causalRestore (p.predict R t) [] R.samples }

theorem predictStrip_valid {Term : Type} (p : Predictor Term) (L : Lattice) (t : Term) (R : Lattice) (k : Term)
    (hv : L.Valid) (h : predictStrip p L t = some (R, k)) : R.Valid ∧ R.SameExtent L := by
  cases h
  exact ⟨⟨(causalStrip_length _ _ _).trans hv.1, causalStrip_lane _ _ _⟩, ⟨rfl, rfl, rfl⟩⟩

theorem predictRestore_strip {Term : Type} (p : Predictor Term) (L : Lattice) (t : Term) (R : Lattice) (k : Term)
    (hv : L.Valid) (h : predictStrip p L t = some (R, k)) : predictRestore p R k = some L := by
  cases h
  have he := p.extent { L with samples := causalStrip (p.predict L t) [] L.samples } L ⟨rfl, rfl, rfl⟩
  simp only [predictRestore, he, causalRestore_strip _ _ _ hv.2]

/-- The formula of any predictor. The reader may choose the term in any way, since the strip takes each term. -/
def causalFormula {Term : Type} (name : String) (places : List Nat) (shapes : List Shape) (p : Predictor Term)
    (read : Lattice → Option Term) (w : Lattice) (hw : w.Valid) (ht : takes read (predictStrip p) w = true) :
    Formula where
  name := name
  places := places
  kind := .additive
  shapes := shapes
  Term := Term
  read := read
  strip := predictStrip p
  restore := predictRestore p
  strip_valid := predictStrip_valid p
  restore_strip := predictRestore_strip p
  read_strips := fun _ _ _ _ => ⟨_, _, rfl⟩
  witness := w
  witness_valid := hw
  witness_takes := ht

/-! ## Two echoes of a signal -/

/-- The parameters of an echo: the level where the traps begin to fill, and the share they release at the first step,
in 1/65536. -/
structure Echo where
  level : Nat
  share : Nat
  deriving DecidableEq, Repr

/-- The echo of the samples `stride` apart, back from the next sample. The distance divides the share. This is the power
law of slope -1 that the WFC3 handbook gives for persistence, and it stands here for the trail too. -/
def echo (stride reach : Nat) (e : Echo) (past : List Nat) : Nat :=
  ((List.range reach).map fun k =>
    if stride * (k + 1) ≤ past.length then
      (past.getD (past.length - stride * (k + 1)) 0 - e.level) * e.share / (65536 * (k + 1))
    else 0).sum

/-- Persistence: the same pixel in the frames before, `reach` of them at most. -/
def persists (reach : Nat) : Predictor Echo where
  predict L e past := echo (L.rows * L.columns) reach e past
  extent L M h := by
    obtain ⟨_, h2, h3⟩ := h
    simp [h2, h3]

/-- A charge trail: the rows before in the same column. In the first rows of a frame, the walk stops at the frame. -/
def trails (reach : Nat) : Predictor Echo where
  predict L e past := echo L.columns (min reach (past.length % (L.rows * L.columns) / L.columns)) e past
  extent L M h := by
    obtain ⟨_, h2, h3⟩ := h
    simp [h2, h3]

/-- Three frames of one pixel row: a bright pixel, and its echo at a half and at a quarter. -/
def echoes : Lattice := ⟨3, 1, 2, [100, 0, 50, 0, 50, 0]⟩

/-- One frame of three rows, with a trail behind the bright pixel of the first. -/
def trailed : Lattice := ⟨1, 3, 2, [100, 0, 50, 0, 50, 0]⟩

/-- "persistence", with fixed parameters in place of a reader. -/
def persistence : Formula :=
  causalFormula "persistence" [40] [.scalar] (persists 2) (fun _ => some ⟨0, 32768⟩) echoes (by decide) (by decide)

/-- "the charge trails", with fixed parameters in place of a reader. -/
def chargeTrail : Formula :=
  causalFormula "the charge trails" [41] [.scalar] (trails 2) (fun _ => some ⟨0, 32768⟩) trailed (by decide) (by decide)

/-- The echo of 100 at a half is 50, and the first echo leaves 0. The second frame echoes at 25 and the first at 25, and
so the third leaves 0 too. -/
example : (predictStrip (persists 2) echoes ⟨0, 32768⟩).map (·.1.samples) = some [100, 0, 0, 0, 0, 0] := by decide

end NoiseCatalog.Formulas
