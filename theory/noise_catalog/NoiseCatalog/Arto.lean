import NoiseCatalog.Integrated
import NoiseCatalog.Formulas.Points

/-!
# arto's sieve: its readers, its two passes, and the count it holds

`arto_sieve.c` runs the sieve over the ten readers of `arto_sieve_readers[]` in two passes.

1. `arto_sieve_alone`: each reader alone on the source. Its count is the bytes of its term's crystal plus the bytes of
   the rest's crystal. The restore follows at once. A reader whose count falls below the start joins the order. It
   goes after each reader whose count lies at or below its own.
2. `arto_sieve_sieved`: the readers of the order, each on the field as the terms kept before it left it. The price of
   an offer is `run->paid + own + rest`: the bytes of the kept terms, of this term, and of the rest. A term that does not
   pay goes back at once.

`arto_sieve_rebuilt` then restores the kept terms, last first, and counts the samples that differ from the source.

The price of a crystal comes from kcr, which this model does not hold. So `own` and `rest` are any functions, and each
theorem holds for every pair of them.

- `sieve_restores`: arto's sieve restores the source, and `arto_sieve_rebuilt` counts 0 samples that differ.
- `sieve_held`: the count the sieve holds is the start, or else exactly the bytes of the kept terms plus the bytes of
  the rest. The comment of `arto_sieve_sieved` asks for that count. So the sieve's last count is the size of what a
  writer of its terms and its rest would write.
- `order_ascending`, `order_pays` and `order_sub`: the order rises by the counts alone, holds only readers that pay
  alone, and holds only readers of the list.
-/

namespace NoiseCatalog.Arto

open NoiseCatalog NoiseCatalog.Formulas Lattice

/-- `arto_sieve_readers[]` in its order. `wide` is a parent of two bytes an element, whose top is 65,535. -/
def readers (wide : Bool) : List Formula :=
  [meanImage, rowBands, columnBands, frameLevels, commonStep, valueRanks, if wide then clips16 else clips8, impulses,
    siteRanks, stepRemainders]

/-- `ARTO_SIEVE_READERS`. -/
theorem readers_count (wide : Bool) : (readers wide).length = 10 := by
  cases wide <;> rfl

/-- The bytes of a term's crystal. -/
abbrev Own := (f : Formula) → f.Term → Nat

/-- `run->paid`: the bytes of the kept terms' crystals. -/
def paid (own : Own) (s : Sieve) : Nat := (s.kept.map (fun k => own k.f k.term)).sum

/-- The price of `arto_sieve_sieved`: `run->paid + own + rest`. -/
def artoPrice (own : Own) (rest : Lattice → Nat) : Price := fun s f k R => paid own s + own f k + rest R

/-- `run->alone[at]` of the first pass: `own + rest`, or the start where the reader offers nothing. -/
def alone (own : Own) (rest : Lattice → Nat) (L : Lattice) (start : Nat) (f : Formula) : Nat :=
  match stripRead f.read f.strip L with
  | none => start
  | some (R, k) => own f k + rest R

/-- The insert of `arto_sieve_alone`: before the first reader whose count lies above the new one's. -/
def insertOrder (a : Formula → Nat) (f : Formula) : List Formula → List Formula
  | [] => [f]
  | g :: gs => if a g > a f then f :: g :: gs else g :: insertOrder a f gs

/-- The order of the first pass: the readers that pay alone, by their counts alone. -/
def order (a : Formula → Nat) (start : Nat) (fs : List Formula) : List Formula :=
  fs.foldl (fun o f => if a f < start then insertOrder a f o else o) []

/-- The whole of `arto -N` on a field: the first pass, then the sieve over the order. -/
def sieve (own : Own) (rest : Lattice → Nat) (L : Lattice) (start : Nat) (fs : List Formula) : Sieve :=
  run (artoPrice own rest) ⟨L, [], start⟩ (order (alone own rest L start) start fs)

/-! ## The restore -/

/-- arto's sieve restores the source. The rest is valid and of its extent, and the restore of the kept terms gives the
source. The count never rises above the start. -/
theorem sieve_restores (own : Own) (rest : Lattice → Nat) (L : Lattice) (start : Nat) (fs : List Formula)
    (hv : L.Valid) :
    let s := sieve own rest L start fs
    s.field.Valid ∧ s.field.SameExtent L ∧ restoreKept s.kept s.field = some L ∧ s.held ≤ start :=
  run_restores _ L start _ hv

/-! ## The count the sieve holds -/

/-- The count is the start before a term is kept, and the bytes of the kept terms and the rest after. -/
def Counted (own : Own) (rest : Lattice → Nat) (start : Nat) (s : Sieve) : Prop :=
  (s.kept = [] ∧ s.held = start) ∨ s.held = paid own s + rest s.field

theorem offer_counted (own : Own) (rest : Lattice → Nat) (start : Nat) (s : Sieve) (f : Formula)
    (h : Counted own rest start s) : Counted own rest start (offer (artoPrice own rest) s f) := by
  unfold offer
  cases hs : stripRead f.read f.strip s.field with
  | none => exact h
  | some p =>
    obtain ⟨R, k⟩ := p
    simp only
    split
    · right
      simp only [artoPrice, paid, List.map_cons, List.sum_cons]
      omega
    · exact h

theorem sieve_held (own : Own) (rest : Lattice → Nat) (L : Lattice) (start : Nat) (fs : List Formula) :
    Counted own rest start (sieve own rest L start fs) := by
  unfold sieve
  generalize order (alone own rest L start) start fs = os
  have key : ∀ (os : List Formula) (s : Sieve), Counted own rest start s →
      Counted own rest start (run (artoPrice own rest) s os) := by
    intro os
    induction os with
    | nil => intro s h; exact h
    | cons f rest' ih =>
      intro s h
      simp only [run, List.foldl_cons]
      exact ih _ (offer_counted own rest start s f h)
  exact key os _ (Or.inl ⟨rfl, rfl⟩)

/-! ## The order of the first pass -/

theorem mem_insertOrder (a : Formula → Nat) (f x : Formula) (l : List Formula) :
    x ∈ insertOrder a f l ↔ x = f ∨ x ∈ l := by
  induction l with
  | nil => simp [insertOrder]
  | cons g gs ih =>
    simp only [insertOrder]
    split
    · simp
    · simp only [List.mem_cons, ih]
      constructor
      · intro hx
        rcases hx with hx | hx | hx
        · exact Or.inr (Or.inl hx)
        · exact Or.inl hx
        · exact Or.inr (Or.inr hx)
      · intro hx
        rcases hx with hx | hx | hx
        · exact Or.inr (Or.inl hx)
        · exact Or.inl hx
        · exact Or.inr (Or.inr hx)

theorem insertOrder_ascending (a : Formula → Nat) (f : Formula) (l : List Formula)
    (h : l.Pairwise (fun x y => a x ≤ a y)) : (insertOrder a f l).Pairwise (fun x y => a x ≤ a y) := by
  induction l with
  | nil => simp [insertOrder]
  | cons g gs ih =>
    rw [List.pairwise_cons] at h
    simp only [insertOrder]
    split
    · rename_i hgt
      rw [List.pairwise_cons]
      refine ⟨?_, List.pairwise_cons.mpr h⟩
      intro y hy
      rcases List.mem_cons.mp hy with rfl | hy
      · omega
      · exact Nat.le_trans (by omega) (h.1 y hy)
    · rename_i hle
      rw [List.pairwise_cons]
      refine ⟨?_, ih h.2⟩
      intro y hy
      rcases (mem_insertOrder a f y gs).mp hy with rfl | hy
      · omega
      · exact h.1 y hy

/-- What holds of the order as the first pass builds it. -/
def OrderHolds (a : Formula → Nat) (start : Nat) (fs o : List Formula) : Prop :=
  o.Pairwise (fun x y => a x ≤ a y) ∧ (∀ x ∈ o, a x < start) ∧ (∀ x ∈ o, x ∈ fs)

theorem order_holds (a : Formula → Nat) (start : Nat) (fs : List Formula) :
    OrderHolds a start fs (order a start fs) := by
  unfold order
  have key : ∀ (rest o : List Formula), (∀ x ∈ rest, x ∈ fs) → OrderHolds a start fs o →
      OrderHolds a start fs (rest.foldl (fun o f => if a f < start then insertOrder a f o else o) o) := by
    intro rest
    induction rest with
    | nil => intro o _ h; exact h
    | cons f fs' ih =>
      intro o hsub h
      simp only [List.foldl_cons]
      apply ih _ (fun x hx => hsub x (List.mem_cons_of_mem f hx))
      split
      · rename_i hpay
        obtain ⟨h1, h2, h3⟩ := h
        refine ⟨insertOrder_ascending a f o h1, ?_, ?_⟩
        · intro x hx
          rcases (mem_insertOrder a f x o).mp hx with rfl | hx
          · exact hpay
          · exact h2 x hx
        · intro x hx
          rcases (mem_insertOrder a f x o).mp hx with rfl | hx
          · exact hsub x List.mem_cons_self
          · exact h3 x hx
      · exact h
  exact key fs [] (fun x hx => hx)
    ⟨List.Pairwise.nil, fun _ hx => absurd hx List.not_mem_nil, fun _ hx => absurd hx List.not_mem_nil⟩

theorem order_ascending (a : Formula → Nat) (start : Nat) (fs : List Formula) :
    (order a start fs).Pairwise (fun x y => a x ≤ a y) := (order_holds a start fs).1

theorem order_pays (a : Formula → Nat) (start : Nat) (fs : List Formula) : ∀ x ∈ order a start fs, a x < start :=
  (order_holds a start fs).2.1

theorem order_sub (a : Formula → Nat) (start : Nat) (fs : List Formula) : ∀ x ∈ order a start fs, x ∈ fs :=
  (order_holds a start fs).2.2

end NoiseCatalog.Arto
