import NoiseCatalog.Lattice
import NoiseCatalog.Catalog

/-!
# A formula of the catalog, and what it must prove to join

A formula is a reader, a strip and a restore over the lattice of the C. The reader reads a term from a lattice. The
strip takes that term out of the lattice, and it gives the rest and the term that the restore needs. The restore puts
the term back. Any one of the three may refuse, as the C does. A refusal is `none`.

A new formula joins the catalog as a value of `Formula`. The structure holds the obligations as fields, and so no
formula joins without its proofs:

- `strip_valid`: the strip of a valid lattice gives a valid lattice of the same extent. The rest is again a lattice
  of the lane, and the next formula can read it.
- `restore_strip`: the restore of the strip gives the lattice back, exactly. This is the bijection on the lattices
  that the strip takes. With it, no formula loses a sample.
- `read_strips`: the strip takes each term that the reader reads from a valid lattice. A reader thus never offers a
  term that its own strip refuses. A refusal of the strip in the C after a read is a fault of the run.
- `witness_valid` and `witness_takes`: a valid lattice where the reader reads a term and the strip takes it, and the
  rest differs from the lattice. So no formula joins with a strip that refuses every lattice, or one that changes none.
  The witness checks by `decide`.

A formula may also prove its efficacy: under a hypothesis on the lattice, the strip lowers a measure it names. That is
a separate structure, `Efficacy`, since a claim of a gain means nothing until it names its measure.
-/

namespace NoiseCatalog

open Lattice

/-- The rest that a strip leaves, where the strip of the term that the reader reads goes through. -/
def stripRead {Term : Type} (read : Lattice → Option Term) (strip : Lattice → Term → Option (Lattice × Term))
    (L : Lattice) : Option (Lattice × Term) :=
  (read L).bind (strip L)

/-- The test of a witness: the reader reads a term at `w`, the strip takes it, and the rest differs from `w`. -/
def takes {Term : Type} (read : Lattice → Option Term) (strip : Lattice → Term → Option (Lattice × Term))
    (w : Lattice) : Bool :=
  match stripRead read strip w with
  | some (R, _) => decide (R ≠ w)
  | none => false

/-- A formula of the catalog, with its proofs. -/
structure Formula where
  /-- the reader's name, as arto prints it -/
  name : String
  /-- the places in `noise_catalog_rows` of the categories that the formula reads, as arto's `named` lists them -/
  places : List Nat
  /-- the kind of its strip: each of its categories must name the same kind, and none may name `drawn` -/
  kind : Strip
  /-- the shapes of its categories' terms -/
  shapes : List Shape
  /-- the term that the strip takes out and the restore puts back -/
  Term : Type
  read : Lattice → Option Term
  strip : Lattice → Term → Option (Lattice × Term)
  restore : Lattice → Term → Option Lattice
  strip_valid : ∀ L t R k, L.Valid → strip L t = some (R, k) → R.Valid ∧ R.SameExtent L
  restore_strip : ∀ L t R k, L.Valid → strip L t = some (R, k) → restore R k = some L
  read_strips : ∀ L t, L.Valid → read L = some t → ∃ R k, strip L t = some (R, k)
  witness : Lattice
  witness_valid : witness.Valid
  witness_takes : takes read strip witness = true

namespace Formula

/-- The witness's strip goes through: the reader reads a term, and the strip takes it. -/
theorem witness_strips (f : Formula) : ∃ R k, stripRead f.read f.strip f.witness = some (R, k) ∧ R ≠ f.witness := by
  have h := f.witness_takes
  revert h
  unfold takes
  cases hs : stripRead f.read f.strip f.witness with
  | none => simp
  | some p =>
    obtain ⟨R, k⟩ := p
    intro h
    exact ⟨R, k, rfl, of_decide_eq_true h⟩

/-- The restore of the witness's strip gives the witness back. So the bijection of the formula holds on a lattice
that it changes, and not only on an empty set of lattices. -/
theorem witness_restores (f : Formula) :
    ∃ R k, stripRead f.read f.strip f.witness = some (R, k) ∧ R ≠ f.witness ∧ f.restore R k = some f.witness := by
  obtain ⟨R, k, hs, hne⟩ := f.witness_strips
  refine ⟨R, k, hs, hne, ?_⟩
  unfold stripRead at hs
  cases hr : f.read f.witness with
  | none => simp [hr] at hs
  | some t =>
    rw [hr] at hs
    exact f.restore_strip f.witness t R k f.witness_valid hs

/-- Two lattices with one rest under one term are one lattice: the strip is injective where it goes through. -/
theorem strip_injective (f : Formula) (L M R : Lattice) (t u k : f.Term) (hL : L.Valid) (hM : M.Valid)
    (hl : f.strip L t = some (R, k)) (hm : f.strip M u = some (R, k)) : L = M := by
  have a := f.restore_strip L t R k hL hl
  have b := f.restore_strip M u R k hM hm
  rw [a] at b
  exact Option.some.inj b

end Formula

/-- The efficacy of a formula: under the hypothesis `Applies`, the strip of the term that the reader reads goes
through, and it lowers `measure`. The structure names its measure, since a gain means nothing until it names one. -/
structure Efficacy (f : Formula) where
  /-- what the claim measures, in words -/
  measureName : String
  measure : Lattice → Nat
  /-- the hypothesis on the lattice under which the formula pays -/
  Applies : Lattice → Prop
  applies_strips : ∀ L, L.Valid → Applies L → ∃ R k, stripRead f.read f.strip L = some (R, k)
  lowers : ∀ L R k, L.Valid → Applies L → stripRead f.read f.strip L = some (R, k) → measure R ≤ measure L
  /-- a lattice where the hypothesis holds and the measure falls strictly -/
  witness : Lattice
  witness_valid : witness.Valid
  witness_applies : Applies witness
  witness_falls : ∃ R k, stripRead f.read f.strip witness = some (R, k) ∧ measure R < measure witness

end NoiseCatalog
