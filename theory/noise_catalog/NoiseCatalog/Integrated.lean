import NoiseCatalog.Formula

/-!
# The integrated sieve

One model of `arto -N` over any list of formulas. The sieve keeps a lattice, the terms it kept, and its count of
bytes. It offers the formulas in order. Each reads the lattice as it stands, after the terms kept before it.
Its strip gives a rest, and the price of the offer is the count with that term out.

The sieve keeps the term where that count falls below its own count. Otherwise it passes over the term, and the C
restores the lattice at once. A formula whose reader finds no term, or whose strip refuses, changes nothing.

The price is any function of the sieve's state, the formula, its term and the rest. So the theorems hold for kcr's
price, for the price of the least of four forms, and for any price a later coder brings. They hold for every list of
formulas in every order, and so for each formula that joins the catalog, with no new proof. `Arto.lean` takes arto's
own two passes and its own price.

- `run_restores`: the restore of the kept terms, last first, gives the source back. The rest is valid, of the source's
  extent, and the count the sieve holds never rises above its start.
- `alone_restores`: the first pass of arto offers each formula alone, and restores at once. The lattice comes back
  whole after each.
- `passed_restores`: a term the sieve passes over goes back at once, and the lattice returns to its state before
  the offer.
-/

namespace NoiseCatalog

open Lattice

/-- A kept term: its formula, and the term that its strip gave. -/
structure Kept where
  f : Formula
  term : f.Term

/-- The restore of the kept terms, the newest first. -/
def restoreKept : List Kept → Lattice → Option Lattice
  | [], R => some R
  | k :: ks, R => (k.f.restore R k.term).bind (restoreKept ks)

/-- The state of the sieve: the lattice as it stands, the kept terms with the newest first, and the count it holds. -/
structure Sieve where
  field : Lattice
  kept : List Kept
  held : Nat

/-- A price: the count of bytes of the set, with the term of the formula out and the rest left. It may read the sieve's
    state, as arto's price reads the bytes of the terms it kept before. -/
abbrev Price := Sieve → (f : Formula) → f.Term → Lattice → Nat

/-- One offer of the sieve. -/
def offer (price : Price) (s : Sieve) (f : Formula) : Sieve :=
  match stripRead f.read f.strip s.field with
  | none => s
  | some (R, k) => if price s f k R < s.held then ⟨R, ⟨f, k⟩ :: s.kept, price s f k R⟩ else s

/-- The sieve over the formulas in order. -/
def run (price : Price) (s : Sieve) (fs : List Formula) : Sieve := fs.foldl (offer price) s

/-- What holds of every state that the sieve reaches from the source `L` and the count `start`. -/
def Holds (L : Lattice) (start : Nat) (s : Sieve) : Prop :=
  s.field.Valid ∧ s.field.SameExtent L ∧ restoreKept s.kept s.field = some L ∧ s.held ≤ start

theorem holds_start (L : Lattice) (start : Nat) (hv : L.Valid) : Holds L start ⟨L, [], start⟩ :=
  ⟨hv, ⟨rfl, rfl, rfl⟩, rfl, Nat.le_refl _⟩

theorem offer_holds (price : Price) (L : Lattice) (start : Nat) (s : Sieve) (f : Formula) (h : Holds L start s) :
    Holds L start (offer price s f) := by
  obtain ⟨hv, he, hr, hh⟩ := h
  unfold offer
  cases hs : stripRead f.read f.strip s.field with
  | none => exact ⟨hv, he, hr, hh⟩
  | some p =>
    obtain ⟨R, k⟩ := p
    simp only
    split
    · rename_i hlt
      unfold stripRead at hs
      cases hread : f.read s.field with
      | none => simp [hread] at hs
      | some t =>
        rw [hread] at hs
        have hs' : f.strip s.field t = some (R, k) := hs
        obtain ⟨hRv, hRe⟩ := f.strip_valid s.field t R k hv hs'
        refine ⟨hRv, ?_, ?_, Nat.le_trans (Nat.le_of_lt hlt) hh⟩
        · obtain ⟨a, b, c⟩ := hRe
          obtain ⟨a', b', c'⟩ := he
          exact ⟨a.trans a', b.trans b', c.trans c'⟩
        · simp only [restoreKept, f.restore_strip s.field t R k hv hs', Option.bind_some]
          exact hr
    · exact ⟨hv, he, hr, hh⟩

theorem run_holds (price : Price) (L : Lattice) (start : Nat) (fs : List Formula) (s : Sieve)
    (h : Holds L start s) : Holds L start (run price s fs) := by
  induction fs generalizing s with
  | nil => exact h
  | cons f rest ih =>
    simp only [run, List.foldl_cons]
    exact ih (offer price s f) (offer_holds price L start s f h)

/-- The integrated theorem. From a valid source, the sieve over any formulas, any price and any start ends at a valid
rest of the source's extent. The restore of its kept terms, last first, gives the source back, and its count is at
most its start. -/
theorem run_restores (price : Price) (L : Lattice) (start : Nat) (fs : List Formula) (hv : L.Valid) :
    let s := run price ⟨L, [], start⟩ fs
    s.field.Valid ∧ s.field.SameExtent L ∧ restoreKept s.kept s.field = some L ∧ s.held ≤ start :=
  run_holds price L start fs ⟨L, [], start⟩ (holds_start L start hv)

/-- The first pass: each formula alone, its strip and then its restore. The lattice comes back whole. -/
theorem alone_restores (f : Formula) (L R : Lattice) (k : f.Term) (hv : L.Valid)
    (hs : stripRead f.read f.strip L = some (R, k)) : f.restore R k = some L := by
  unfold stripRead at hs
  cases hread : f.read L with
  | none => simp [hread] at hs
  | some t =>
    rw [hread] at hs
    exact f.restore_strip L t R k hv hs

/-- A term that the sieve passes over goes back at once. The restore of its strip gives the lattice before the
offer, and the sieve's state stays as it was. -/
theorem passed_restores (price : Price) (s : Sieve) (f : Formula) (R : Lattice) (k : f.Term) (hv : s.field.Valid)
    (hs : stripRead f.read f.strip s.field = some (R, k)) (hp : ¬ price s f k R < s.held) :
    f.restore R k = some s.field ∧ offer price s f = s := by
  refine ⟨alone_restores f s.field R k hv hs, ?_⟩
  unfold offer
  rw [hs]
  simp [hp]

end NoiseCatalog
